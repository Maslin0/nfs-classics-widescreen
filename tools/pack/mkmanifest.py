# Writes installer/manifest.json for the GitHub installer: for every part, what to take from the disc and,
# for every third-party file of a working install, which official archive it comes from (with its MD5).
# Needs the third-party archives in DL and 7-Zip. Usage: python -I mkmanifest.py <repo dir>
import os, sys, json, hashlib, zipfile, subprocess, fnmatch, shutil, tempfile

GAMES = r'D:\Games\NFS'
DISC = r'D:\Games\NFS\_work\disc'
DL = r'D:\Games\NFS\_work\dl'
SZ = r'C:\Program Files\7-Zip\7z.exe'
REPO = sys.argv[1]

# third-party archives: official download (url) or a page to download it from by hand (manual)
SOURCES = {
    'dgv': dict(name='dgVoodoo2 2.87.6', file='dgVoodoo2_87_6.zip', local=r'dgv\dgVoodoo2_87_6.zip',
                url='https://github.com/dege-diosg/dgVoodoo2/releases/download/2.87.6/dgVoodoo2_87_6.zip',
                page='https://github.com/dege-diosg/dgVoodoo2/releases/tag/2.87.6'),
    'sp': dict(name='SilentPatch NFS90s', file='SilentPatchNFS90s.zip', local=r'sp\SilentPatchNFS90s.zip',
               url='https://github.com/CookiePLMonster/SilentPatchNFS90s/releases/download/BUILD-1/SilentPatchNFS90s.zip',
               page='https://github.com/CookiePLMonster/SilentPatchNFS90s/releases'),
    'xidi': dict(name='Xidi 5.0.0', file='Xidi-v5.0.0.zip', local=r'xidi\Xidi-v5.0.0.zip',
                 url='https://github.com/samuelgr/Xidi/releases/download/v5.0.0/Xidi-v5.0.0.zip',
                 page='https://github.com/samuelgr/Xidi/releases/tag/v5.0.0'),
    'verok2': dict(name="Verok's NFS II SE patch 1.05", file='nfs2_se_patch_1.05.zip', local=r'verok\nfs2_se_patch_1.05.zip',
                   password='pcgw', manual=True, pattern='nfs2_se_patch_1.05*.zip',
                   page='https://community.pcgamingwiki.com/files/file/2448-need-for-speed-ii-second-edition-patch-by-verok-verokster-105/'),
    'veg3': dict(name='NFS3 Modern Patch (VEG)', file='nfs3_modern_patch.7z', local=r'veg3\nfs3_modern_patch.7z',
                 url='https://veg.by/files/nfs3/nfs3_modern_patch.7z', page='https://veg.by/en/projects/nfs3/'),
    'veg4': dict(name='NFS4 Modern Patch (VEG)', file='nfs4_modern_patch.7z', local=r'veg4\nfs4_modern_patch.7z',
                 url='https://veg.by/files/nfs4/nfs4_modern_patch.7z', page='https://veg.by/en/projects/nfs4/'),
    'vk4': dict(name='NFS4 Vulkan Thrash driver (UltraJericho)', file='NFS4-Vulkan.2.zip', local=r'vk4\NFS4-Vulkan.2.zip',
                manual=True, pattern='NFS4-Vulkan*.zip',
                page='https://www.moddb.com/games/need-for-speed-high-stakes/downloads/nfs4-vulkan'),
    'verok5': dict(name="Verok's NFS5 patch 1.06", file='nfs5_pu_patch_1.06.7z', local=r'verok5\nfs5_pu_patch_1.06.7z',
                   password='NFS', url='https://www.dropbox.com/s/i80a8u5nbm1uldz/nfs5_pu_patch_1.06.7z?dl=1',
                   page='https://community.pcgamingwiki.com/files/file/2708-veroks-verokster-need-for-speed-v-porsche-unleashed-patch-v106/'),
}
PARTS = {   # title, exe, readme, preferred archives (in order)
    'NFS1SE': ('The Need for Speed SE', 'NFS_WIN.EXE', 'README_nfs1fix.txt', ['dgv']),
    'NFS2SE': ('Need for Speed II SE', 'nfs2se.exe', 'README_16x9_gamepad.txt', ['verok2', 'sp', 'xidi']),
    'NFS3': ('Need for Speed III: Hot Pursuit', 'nfs3.exe', 'README_16x9_gamepad.txt', ['veg3', 'sp', 'xidi']),
    'NFS4': ('Need for Speed: High Stakes', 'nfs4.exe', 'README_16x9_gamepad.txt', ['veg4', 'vk4', 'sp', 'xidi', 'veg3']),
    'NFS5': ('Need for Speed: Porsche Unleashed', 'nfs5.exe', 'README_16x9_gamepad.txt', ['verok5', 'sp', 'xidi']),
}
# my own binaries: built from the sources here, shipped in the GitHub release
MINE = {'NFS1SE': ['IFORCE.DLL', 'DPLAY.dll'], 'NFS2SE': [r'Drivers\hudfix\hudfix.dll'],
        'NFS3': [r'drivers\legendfix\legendfix.dll'], 'NFS4': [r'drivers\legendfix\legendfix.dll'],
        'NFS5': ['cdsfix.asi', 'padnav.asi', r'Drivers\wsfix\wsfix.dll']}

def md5(p):
    m = hashlib.md5()
    with open(p, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''): m.update(b)
    return m.hexdigest()
def sha256(p):
    m = hashlib.sha256()
    with open(p, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''): m.update(b)
    return m.hexdigest()

src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'build.py'), encoding='utf-8').read()
SKIP = eval(src[src.index('SKIP = ') + 7: src.index(']', src.index('SKIP = ')) + 1])
def skipped(rel):
    r = rel.lower(); return any(fnmatch.fnmatch(r, s) or fnmatch.fnmatch(os.path.basename(r), s) for s in SKIP)
def walk(root):
    files, dirs = {}, set()
    for dp, dn, fn in os.walk(root):
        rel = os.path.relpath(dp, root)
        if rel.lower().startswith('_patch'): continue
        if rel != '.' and not dn and not fn: dirs.add(rel)
        for f in fn:
            full = os.path.join(dp, f); files[os.path.relpath(full, root)] = full
    return files, dirs

# index every file of every archive by MD5
tmp = tempfile.mkdtemp(prefix='nfsman_')
idx = {}
for k, s in SOURCES.items():
    a = os.path.join(DL, s['local']); d = os.path.join(tmp, k)
    s['sha256'] = sha256(a)
    subprocess.run([SZ, 'x', '-y', '-p' + s.get('password', '-'), '-o' + d, a], capture_output=True, check=True)
    for dp, dn, fn in os.walk(d):
        for f in fn:
            full = os.path.join(dp, f); idx.setdefault(md5(full), []).append((k, os.path.relpath(full, d)))
shutil.rmtree(tmp, ignore_errors=True)

man = {'sources': {}, 'parts': {}}
used = set()
for part, (title, exe, readme, pref) in PARTS.items():
    inst, disc = os.path.join(GAMES, part), os.path.join(DISC, part)
    I, empty = walk(inst)
    D = {k.lower(): v for k, v in walk(disc)[0].items()}
    top = {n.lower(): n for n in os.listdir(disc)}
    rg = os.path.join(REPO, part.lower(), 'game')
    R = {k.lower() for k in walk(rg)[0]}
    same, files, missing = set(), [], []
    for rel, full in sorted(I.items()):
        d = D.get(rel.lower())
        if d is not None and os.path.getsize(d) == os.path.getsize(full) and md5(d) == md5(full):
            same.add(rel.split(os.sep)[0].lower()); continue
        if skipped(rel) or rel.lower() in R or rel in MINE[part]: continue
        h = md5(full); c = idx.get(h, [])
        c = sorted(c, key=lambda x: pref.index(x[0]) if x[0] in pref else 99)
        if not c: missing.append(rel); continue
        files.append([rel, c[0][0], c[0][1], h]); used.add(c[0][0])
    if missing: sys.exit('%s: no source for %s (add to the repo game folder?)' % (part, missing))
    extra = []
    if part == 'NFS1SE': extra.append(r'SIMDATA\CARSPECS\BY_R&T')   # disc copy-protection marker, must go
    man['parts'][part] = dict(title=title, exe=exe, readme=readme, game=part.lower() + '/game',
                              take=sorted(top[n] for n in same), dirs=sorted(empty), remove=extra,
                              mine=MINE[part], files=files)
    print(part, 'take', man['parts'][part]['take'], '| third-party files', len(files), '| sources', sorted({f[1] for f in files}))
for k in SOURCES:
    if k in used: man['sources'][k] = {x: y for x, y in SOURCES[k].items() if x != 'local'}
os.makedirs(os.path.join(REPO, 'installer'), exist_ok=True)
json.dump(man, open(os.path.join(REPO, 'installer', 'manifest.json'), 'w', encoding='utf-8', newline='\n'), indent=1)
print('ok')
