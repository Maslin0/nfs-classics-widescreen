# List files in an install that are new or differ from the original disc (case-insensitive paths).
import os, sys, hashlib
inst, disc = sys.argv[1], sys.argv[2]
def walk(root):
    r = {}
    for dp, dn, fn in os.walk(root):
        for f in fn:
            full = os.path.join(dp, f); r[os.path.relpath(full, root).lower()] = full
    return r
def h(p):
    m = hashlib.md5()
    with open(p, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''): m.update(b)
    return m.hexdigest()
I, D = walk(inst), walk(disc)
for rel in sorted(I):
    if rel.startswith('_patch'): continue
    p = I[rel]; d = D.get(rel)
    if d is None: print('NEW ', os.path.relpath(p, inst), os.path.getsize(p))
    elif os.path.getsize(p) != os.path.getsize(d) or h(p) != h(d): print('MOD ', os.path.relpath(p, inst), os.path.getsize(p))
