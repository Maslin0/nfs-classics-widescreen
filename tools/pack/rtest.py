# Tests the GitHub installer: unpack the release zip, install parts with a fresh download cache
# (only the two hand-downloaded archives pre-seeded unless RTEST_NOSEED), compare with the working installs.
import zipfile, subprocess, os, shutil, sys, hashlib, fnmatch
T = r'D:\Games\NFS\_work\rtest'; G = r'D:\Games\NFS'; DL = r'D:\Games\NFS\_work\dl'
shutil.rmtree(T, ignore_errors=True); os.makedirs(T)
zipfile.ZipFile(r'D:\Games\NFS\_work\nfs-classics-widescreen.zip').extractall(T)
rel = os.path.join(T, 'nfs-classics-widescreen'); cache = os.path.join(T, 'cache'); os.makedirs(cache)
if not os.environ.get('RTEST_NOSEED'):
    for f in (r'verok\nfs2_se_patch_1.05.zip', r'vk4\NFS4-Vulkan.2.zip'): shutil.copy(os.path.join(DL, f), cache)
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'build.py'), encoding='utf-8').read()
SKIP = eval(src[src.index('SKIP = ') + 7: src.index(']', src.index('SKIP = ')) + 1])
def skipped(r): r = r.lower(); return any(fnmatch.fnmatch(r, s) or fnmatch.fnmatch(os.path.basename(r), s) for s in SKIP)
def md5(p): m = hashlib.md5(); m.update(open(p, 'rb').read()); return m.hexdigest()
def tree(r):
    out = {}
    for dp, dn, fn in os.walk(r):
        for f in fn: full = os.path.join(dp, f); out[os.path.relpath(full, r).lower()] = full
    return out
for p in sys.argv[1:] or ['NFS1SE', 'NFS2SE', 'NFS3', 'NFS4', 'NFS5']:
    dst = os.path.join(T, p)
    img = os.environ.get('ITEST_IMAGE_' + p)
    args = ['-Image', img] if img else ['-Source', os.path.join(r'D:\Games\NFS\_work\disc', p)]
    r = subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', os.path.join(rel, 'installer', 'install.ps1'),
                        '-Part', p, '-Target', dst, '-Cache', cache, '-NoPause', '-NoShortcut'] + args, capture_output=True, text=True)
    A, B = tree(dst), tree(os.path.join(G, p))
    missing = [k for k in B if not k.startswith('_patch') and not skipped(k) and k not in A]
    differ = [k for k in B if not k.startswith('_patch') and not skipped(k) and k in A and md5(A[k]) != md5(B[k])]
    extra = [k for k in A if k not in B]
    print(p, 'files', len(A), '| missing', len(missing), missing[:6], '| differ', len(differ), differ[:6], '| extra', len(extra), extra[:6])
    print('   ', ' / '.join(l.strip() for l in r.stdout.strip().splitlines()[-4:]) if r.stdout.strip() else r.stderr[:300])
print('cache:', sorted(os.listdir(cache)))
