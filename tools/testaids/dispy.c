// Test aid: logs how nfs5.exe reads joysticks (DirectInput devices + WinMM joyGetPosEx) to dispy.log.
#include <windows.h>
#include <stdio.h>

static FILE *lg;
static void L(const char *fmt, ...) { va_list a; va_start(a, fmt); vfprintf(lg, fmt, a); va_end(a); fflush(lg); }

typedef HRESULT (WINAPI *GDS)(void *, DWORD, void *);
typedef HRESULT (WINAPI *ACQ)(void *);
typedef HRESULT (WINAPI *CDEV)(void *, const GUID *, void **, void *);
typedef HRESULT (WINAPI *DIC)(HINSTANCE, DWORD, void **, void *);
typedef UINT (WINAPI *JGP)(UINT, void *);

static GDS oGDS[8]; static ACQ oAcq[8]; static void *vts[8]; static int nvt;
static CDEV oCDev; static DIC oDIC; static JGP oJGP;
static LONG cnt[8], jcnt;

#define MKGDS(n) static HRESULT WINAPI gds##n(void *d, DWORD sz, void *buf) { \
    HRESULT r = oGDS[n](d, sz, buf); LONG c = InterlockedIncrement(&cnt[n]); \
    if (c % 200 == 1) { LONG *v = (LONG *)buf; L("GDS vt%d dev %p sz %lu r %08lx n %ld ret %p | %ld %ld %ld | b %08lx %08lx\n", n, d, sz, r, c, _ReturnAddress(), \
        sz >= 12 ? v[0] : 0, sz >= 12 ? v[1] : 0, sz >= 12 ? v[2] : 0, sz >= 56 ? v[12] : 0, sz >= 56 ? v[13] : 0); } return r; } \
    static HRESULT WINAPI acq##n(void *d) { HRESULT r = oAcq[n](d); L("Acquire vt%d dev %p r %08lx\n", n, d, r); return r; }
MKGDS(0) MKGDS(1) MKGDS(2) MKGDS(3)
static GDS hg[] = { gds0, gds1, gds2, gds3 }; static ACQ ha[] = { acq0, acq1, acq2, acq3 };

static void hookvt(void *dev)
{
    void **vt = *(void ***)dev; int i; DWORD old;
    for (i = 0; i < nvt; i++) if (vts[i] == vt) return;
    if (nvt >= 4) return;
    vts[nvt] = vt; oGDS[nvt] = (GDS)vt[9]; oAcq[nvt] = (ACQ)vt[7];
    VirtualProtect(vt, 64 * 4, PAGE_EXECUTE_READWRITE, &old);
    vt[9] = (void *)hg[nvt]; vt[7] = (void *)ha[nvt];
    L("hooked vtable %d %p for dev %p\n", nvt, vt, dev); nvt++;
}

static HRESULT WINAPI myCDev(void *di, const GUID *g, void **dev, void *o)
{
    HRESULT r = oCDev(di, g, dev, o);
    L("CreateDevice guid %08lx r %08lx dev %p\n", g->Data1, r, r == 0 ? *dev : 0);
    if (r == 0) hookvt(*dev);
    return r;
}

static HRESULT WINAPI myDIC(HINSTANCE h, DWORD v, void **di, void *o)
{
    HRESULT r = oDIC(h, v, di, o); DWORD old;
    L("DirectInputCreateA ver %lx r %08lx\n", v, r);
    if (r == 0 && !oCDev) { void **vt = *(void ***)*di; oCDev = (CDEV)vt[3]; VirtualProtect(vt, 16, PAGE_EXECUTE_READWRITE, &old); vt[3] = (void *)myCDev; }
    return r;
}

typedef struct { DWORD dwSize, dwFlags, x, y, z, r, u, v, b, bn, pov, r1, r2; } JIX;
static UINT WINAPI myJGP(UINT id, void *p)
{
    UINT r = oJGP(id, p); JIX *j = (JIX *)p; LONG c = InterlockedIncrement(&jcnt);
    if (c % 200 == 1) L("joyGetPosEx id %u r %u n %ld ret %p fl %lx | %lu %lu %lu | b %lx\n", id, r, c, _ReturnAddress(), j->dwFlags, j->x, j->y, j->z, j->b);
    return r;
}

static void iat(const char *dll, const char *fn, void *nf, void **orig)
{
    BYTE *b = (BYTE *)GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)(b + nt->OptionalHeader.DataDirectory[1].VirtualAddress);
    for (; d->Name; d++) {
        IMAGE_THUNK_DATA *o, *t; DWORD old;
        if (_stricmp((char *)b + d->Name, dll)) continue;
        o = (IMAGE_THUNK_DATA *)(b + (d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk));
        t = (IMAGE_THUNK_DATA *)(b + d->FirstThunk);
        for (; o->u1.AddressOfData; o++, t++) {
            if (o->u1.Ordinal & IMAGE_ORDINAL_FLAG) continue;
            if (strcmp((char *)((IMAGE_IMPORT_BY_NAME *)(b + o->u1.AddressOfData))->Name, fn)) continue;
            *orig = (void *)t->u1.Function;
            VirtualProtect(&t->u1.Function, 4, PAGE_EXECUTE_READWRITE, &old); t->u1.Function = (DWORD)nf;
            L("IAT %s!%s hooked\n", dll, fn); return;
        }
    }
    L("IAT %s!%s not found\n", dll, fn);
}

static LONG CALLBACK veh(EXCEPTION_POINTERS *e)
{
    DWORD c = e->ExceptionRecord->ExceptionCode; HMODULE m = 0; char mn[MAX_PATH] = "?"; void *a = e->ExceptionRecord->ExceptionAddress; CONTEXT *x = e->ContextRecord; DWORD *sp; int i;
    if (c != 0xC0000005 && c != 0xC000001D && c != 0xC0000094) return EXCEPTION_CONTINUE_SEARCH;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)a, &m); GetModuleFileNameA(m, mn, MAX_PATH);
    L("EXC %08lx at %p (%s+%lx) info %lx %lx eax %lx ebx %lx ecx %lx edx %lx esi %lx edi %lx ebp %lx esp %lx\n", c, a, mn, (DWORD)a - (DWORD)m,
      e->ExceptionRecord->ExceptionInformation[0], e->ExceptionRecord->ExceptionInformation[1], x->Eax, x->Ebx, x->Ecx, x->Edx, x->Esi, x->Edi, x->Ebp, x->Esp);
    sp = (DWORD *)x->Esp; L("stack:"); for (i = 0; i < 24; i++) L(" %lx", sp[i]); L("\n");
    return EXCEPTION_CONTINUE_SEARCH;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID v)
{
    if (r == DLL_PROCESS_ATTACH) {
        lg = fopen("dispy.log", "w");
        AddVectoredExceptionHandler(1, veh);
        iat("DINPUT.dll", "DirectInputCreateA", (void *)myDIC, (void **)&oDIC);
        iat("WINMM.dll", "joyGetPosEx", (void *)myJGP, (void **)&oJGP);
    }
    return TRUE;
}
