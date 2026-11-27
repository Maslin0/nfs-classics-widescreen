# Builds the GitHub release zip: the repo's installer + every part's game folder with my built binaries
# (taken from the working installs). No game files, no third-party files.
# Usage: python -I mkrelease.py <repo dir> <out zip>
import os, sys, json, zipfile
REPO, OUT = sys.argv[1], sys.argv[2]
G = r'D:\Games\NFS'
man = json.load(open(os.path.join(REPO, 'installer', 'manifest.json'), encoding='utf-8'))
top = 'nfs-classics-widescreen'
with zipfile.ZipFile(OUT, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for f in ('install.bat', 'LICENSE', 'README.md'): z.write(os.path.join(REPO, f), top + '/' + f)
    for f in os.listdir(os.path.join(REPO, 'installer')): z.write(os.path.join(REPO, 'installer', f), top + '/installer/' + f)
    for part, p in man['parts'].items():
        gd = os.path.join(REPO, p['game'])
        for dp, dn, fn in os.walk(gd):
            for f in fn:
                full = os.path.join(dp, f)
                if os.path.relpath(full, gd).lower() in [b.lower() for b in p['mine']]: continue   # local build output
                z.write(full, top + '/' + p['game'] + '/' + os.path.relpath(full, gd).replace('\\', '/'))
        for b in p['mine']:
            z.write(os.path.join(G, part, b), top + '/' + p['game'] + '/' + b.replace('\\', '/'))
print(OUT, os.path.getsize(OUT) // 1024, 'KB')
