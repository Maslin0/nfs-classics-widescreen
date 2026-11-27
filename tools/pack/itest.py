# Unpack each patch zip, run its install.bat on the unpacked disc into a test folder, compare with the real install.
import zipfile, subprocess, os, shutil, sys, hashlib, fnmatch
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
T = r'D:\Games\NFS\_work\itest'; P = r'D:\Repacks\NFS Part I\Patches'
shutil.rmtree(T, ignore_errors=True); os.makedirs(T)
def md5(p):
    m = hashlib.md5(); m.update(open(p, 'rb').read()); return m.hexdigest()
def tree(r):
    out = {}
    for dp, dn, fn in os.walk(r):
        for f in fn: full = os.path.join(dp, f); out[os.path.relpath(full, r).lower()] = full
    return out
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'build.py'), encoding='utf-8').read()
SKIP = eval(src[src.index('SKIP = ') + 7: src.index(']', src.index('SKIP = ')) + 1])
def skipped(rel): return any(fnmatch.fnmatch(rel, s) or fnmatch.fnmatch(os.path.basename(rel), s) for s in SKIP)
for p in sys.argv[1:] or ['NFS1SE', 'NFS2SE', 'NFS3', 'NFS4', 'NFS5']:
    z = os.path.join(T, 'z_' + p); zipfile.ZipFile(os.path.join(P, p + '_16x9_gamepad.zip')).extractall(z)
    dst = os.path.join(T, p)
    img = os.environ.get('ITEST_IMAGE_' + p)     # test from the disc image instead of the unpacked disc
    args = ['-Image', img] if img else ['-Source', os.path.join(r'D:\Games\NFS\_work\disc', p)]
    r = subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', os.path.join(z, 'install.ps1')] + args +
                       ['-Target', dst, '-NoPause', '-NoShortcut'], capture_output=True, text=True, cwd=z)
    A, B = tree(dst), tree(os.path.join(r'D:\Games\NFS', p))
    missing = [k for k in B if not k.startswith('_patch') and not skipped(k) and k not in A]
    differ = [k for k in B if not k.startswith('_patch') and not skipped(k) and k in A and md5(A[k]) != md5(B[k])]
    extra = [k for k in A if k not in B and not k.startswith('_patch')]
    ro = [k for k in A if not os.access(A[k], os.W_OK)]
    emp = [os.path.relpath(dp, os.path.join(r'D:\Games\NFS', p)) for dp, dn, fn in os.walk(os.path.join(r'D:\Games\NFS', p)) if not dn and not fn and '_patch' not in dp]
    noemp = [e for e in emp if not os.path.isdir(os.path.join(dst, e))]
    print(p, 'files', len(A), '| missing', len(missing), missing[:6], '| differ', differ[:6], '| extra', len(extra), extra[:6], '| readonly', len(ro), '| empty dirs missing', noemp[:5])
    print('   bat tail:', r.stdout.strip().splitlines()[-2:] if r.stdout.strip() else r.stderr[:200])
