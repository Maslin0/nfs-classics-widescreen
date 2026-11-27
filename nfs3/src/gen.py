# Generates names.h and stubs.h for a Thrash proxy from the real driver's export list.
# Hooked functions (implemented in legendfix.c as __stdcall H_<name>) are listed in HOOK; everything else is
# forwarded by a naked __stdcall jump stub S_<name> with the same decorated size. Exports via /EXPORT pragmas.
# Usage: python gen.py <real driver dll>
import pefile, sys, re
real = sys.argv[1]
HOOK = {'_THRASH_pageflip@0', '_THRASH_treset@0', '_THRASH_drawtri@12', '_THRASH_drawquad@16',
        '_THRASH_drawtrimesh@12', '_THRASH_drawquadmesh@12', '_THRASH_talloc@20'}
pe = pefile.PE(real)
names = sorted(e.name.decode() for e in pe.DIRECTORY_ENTRY_EXPORT.symbols if e.name and e.name.startswith(b'_THRASH_'))
with open('names.h', 'w') as f:
    f.write('#define NFN %d\nstatic const char *g_names[NFN] = {\n' % len(names))
    f.write(',\n'.join('  "%s"' % n for n in names) + '\n};\n')
    for i, n in enumerate(names):
        m = re.match(r'_THRASH_(\w+)@(\d+)', n); f.write('#define IX_%s_%s %d\n' % (m.group(1), m.group(2), i))
with open('stubs.h', 'w') as f:
    for i, n in enumerate(names):
        m = re.match(r'_THRASH_(\w+)@(\d+)', n); fn, sz = m.group(1), int(m.group(2))
        if n in HOOK:
            f.write('#pragma comment(linker, "/EXPORT:%s=_H_%s@%d")\n' % (n, fn, sz))
        else:
            args = ', '.join('int a%d' % k for k in range(sz // 4)) or 'void'
            f.write('__declspec(naked) void __stdcall S_%s_%d(%s) { __asm { jmp dword ptr [g_fn + %d] } }\n' % (fn, sz, args, i * 4))
            f.write('#pragma comment(linker, "/EXPORT:%s=_S_%s_%d@%d")\n' % (n, fn, sz, sz))
print(len(names), 'exports')
