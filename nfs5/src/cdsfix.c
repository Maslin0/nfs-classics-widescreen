// cdsfix.asi — loaded by the Ultimate ASI Loader (version.dll; winmm.dll is Xidi's WinMM wrapper).
// Verok's OpenGL thrash drivers for NFS5 test the display mode with ChangeDisplaySettingsExA and abort with
// "Bad display mode" when Windows rejects it (e.g. 16-bit colour or an odd refresh rate on Windows 10/11).
// This hook retries a rejected mode as 32-bit at the default refresh rate, and when that matches the current
// desktop mode it reports success without switching modes at all.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
typedef LONG (WINAPI *CDSX)(LPCSTR, DEVMODEA *, HWND, DWORD, LPVOID);
static CDSX orig;
static void lg(const char *fmt, ...) {
    FILE *f = fopen("cdsfix.log", "a"); if (!f) return;
    va_list a; va_start(a, fmt); vfprintf(f, fmt, a); va_end(a); fputc('\n', f); fclose(f);
}
static LONG WINAPI my_cds(LPCSTR dev, DEVMODEA *dm, HWND h, DWORD fl, LPVOID p) {
    LONG r = orig(dev, dm, h, fl, p);
    if (dm) lg("CDS dev=%s fl=%08lx fields=%08lx %lux%lux%lu @%lu -> %ld", dev ? dev : "-", fl, dm->dmFields,
               dm->dmPelsWidth, dm->dmPelsHeight, dm->dmBitsPerPel, dm->dmDisplayFrequency, r);
    if (r != DISP_CHANGE_SUCCESSFUL && dm) {
        DEVMODEA cur = { 0 }; cur.dmSize = sizeof cur;
        EnumDisplaySettingsA(dev, ENUM_CURRENT_SETTINGS, &cur);
        DEVMODEA m = *dm;
        m.dmFields &= ~DM_DISPLAYFREQUENCY; m.dmBitsPerPel = 32; m.dmFields |= DM_BITSPERPEL;
        // no size given, or bigger than this monitor (fe.txt copied from another PC): use the desktop size
        if (!(m.dmFields & DM_PELSWIDTH) || m.dmPelsWidth > cur.dmPelsWidth || m.dmPelsHeight > cur.dmPelsHeight) {
            m.dmPelsWidth = cur.dmPelsWidth; m.dmPelsHeight = cur.dmPelsHeight; m.dmFields |= DM_PELSWIDTH | DM_PELSHEIGHT;
        }
        if (m.dmPelsWidth == cur.dmPelsWidth && m.dmPelsHeight == cur.dmPelsHeight) r = DISP_CHANGE_SUCCESSFUL;
        else r = orig(dev, &m, h, fl, p);
        lg("  retry %lux%lux32 -> %ld", m.dmPelsWidth, m.dmPelsHeight, r);
    }
    return r;
}
// The game keeps only the first ~22 display modes, so on modern monitors the desktop mode (e.g. 1920x1080) falls
// off its list. Report a short list instead: a few common modes plus the current desktop mode, all 32-bit.
typedef BOOL (WINAPI *EDS)(LPCSTR, DWORD, DEVMODEA *);
static EDS orig_eds;
static BOOL WINAPI my_eds(LPCSTR dev, DWORD n, DEVMODEA *dm) {
    if ((int)n < 0 || !dm) return orig_eds(dev, n, dm);
    static const int std[][2] = { { 640, 480 }, { 800, 600 }, { 1024, 768 }, { 1280, 720 }, { 1280, 960 }, { 1600, 900 }, { 1600, 1200 }, { 1920, 1080 }, { 2560, 1440 }, { 3840, 2160 } };
    DEVMODEA cur = { 0 }; cur.dmSize = sizeof cur;
    if (!orig_eds(dev, ENUM_CURRENT_SETTINGS, &cur)) return orig_eds(dev, n, dm);
    // A profile stores its resolution as an index into the game's sorted list, where 0 is the built-in 640x480.
    // Listing only the desktop mode makes index 1 (set in savedata\XXDefXX.sav) the monitor's own resolution on
    // any PC. With the file cdsfix.modes next to nfs5.exe the smaller standard modes are listed too (then the
    // index of the desktop mode depends on the monitor and has to be chosen in Options > Graphics).
    int list[16][2], k = 0;
    list[k][0] = cur.dmPelsWidth; list[k][1] = cur.dmPelsHeight; k++;
    for (int i = 0; i < 10 && GetFileAttributesA("cdsfix.modes") != INVALID_FILE_ATTRIBUTES; i++)
        if ((DWORD)std[i][0] <= cur.dmPelsWidth && (DWORD)std[i][1] <= cur.dmPelsHeight &&
            !(std[i][0] == (int)cur.dmPelsWidth && std[i][1] == (int)cur.dmPelsHeight)) { list[k][0] = std[i][0]; list[k][1] = std[i][1]; k++; }
    if ((int)n >= k) return FALSE;
    WORD size = dm->dmSize; WORD extra = dm->dmDriverExtra;
    *dm = cur; dm->dmSize = size; dm->dmDriverExtra = extra;
    dm->dmPelsWidth = list[n][0]; dm->dmPelsHeight = list[n][1]; dm->dmBitsPerPel = 32;
    dm->dmFields = DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYFREQUENCY;
    return TRUE;
}
static void *hotpatch(const char *fn, void *dst) {
    BYTE *f = (BYTE *)GetProcAddress(LoadLibraryA("user32.dll"), fn); DWORD o;
    if (!f || f[0] != 0x8B || f[1] != 0xFF) { lg("not hooked %s", fn); return 0; }
    VirtualProtect(f - 5, 7, PAGE_EXECUTE_READWRITE, &o);
    f[-5] = 0xE9; *(DWORD *)(f - 4) = (DWORD)((BYTE *)dst - f); *(WORD *)f = 0xF9EB;
    VirtualProtect(f - 5, 7, o, &o);
    return f + 2;
}
// Force feedback: nfs5.exe (Verok 1.06, sub_5335xx) marks an effect slot as used before IDirectInputDevice2::CreateEffect
// and leaves it marked when CreateEffect fails, so the next stop-all-effects pass calls Stop() on a NULL effect and the
// game dies at race start whenever a joystick is bound. On failure (0x5336e9) free the slot (esi = slot * 0x90) first.
static __declspec(naked) void ff_fail(void) {
    __asm {
        mov dword ptr [esi + 0x69cb9c], 0xFFFFFFFF
        pop edi
        pop esi
        pop ebp
        or eax, 0xFFFFFFFF
        pop ebx
        add esp, 0x10
        ret
    }
}
static void ff_patch(void) {
    static const BYTE expect[] = { 0x5F, 0x5E, 0x5D, 0x83, 0xC8, 0xFF, 0x5B, 0x83, 0xC4, 0x10, 0xC3 };
    BYTE *p = (BYTE *)0x5336e9; DWORD o;
    if (IsBadReadPtr(p, sizeof expect) || memcmp(p, expect, sizeof expect)) { lg("ff fix: code mismatch, not applied"); return; }
    VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &o);
    p[0] = 0xE9; *(DWORD *)(p + 1) = (DWORD)((BYTE *)ff_fail - (p + 5));
    VirtualProtect(p, 5, o, &o);
    lg("ff fix applied");
}
// Profiles: the game makes every new profile (and rewrites savedata\XXDefXX.sav) with resolution index 0, the
// built-in 640x480, which makes races 4:3. When a .sav is opened for reading, index 0 becomes 1 = the desktop mode
// (the only listed one, see my_eds). Skipped when cdsfix.modes exists (then the user picks the mode in the menu).
typedef HANDLE (WINAPI *CFA)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
static CFA orig_cfa;
static void fix_profile(LPCSTR name) {
    static const char key[] = "Graphics.Resolutions";
    HANDLE h = orig_cfa(name, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD n = GetFileSize(h, NULL), rd = 0;
    if (n > 0 && n < (8u << 20)) {
        char *b = (char *)malloc(n);
        if (b && ReadFile(h, b, n, &rd, NULL) && rd == n) {
            for (DWORD i = 0; i + sizeof key + 4 <= n; i++) {
                if (memcmp(b + i, key, sizeof key)) continue;   // includes the terminating 0
                DWORD *v = (DWORD *)(b + i + sizeof key);
                if (*v == 0) {
                    DWORD one = 1, wr;
                    SetFilePointer(h, i + sizeof key, NULL, FILE_BEGIN); WriteFile(h, &one, 4, &wr, NULL);
                    lg("profile %s: resolution 640x480 -> desktop", name);
                }
                break;
            }
        }
        free(b);
    }
    CloseHandle(h);
}
static HANDLE WINAPI my_cfa(LPCSTR name, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD fl, HANDLE t) {
    size_t l = name ? strlen(name) : 0;
    if (l > 4 && !_stricmp(name + l - 4, ".sav") && (acc & GENERIC_READ) && !(acc & GENERIC_WRITE) &&
        GetFileAttributesA("cdsfix.modes") == INVALID_FILE_ATTRIBUTES)
        fix_profile(name);
    return orig_cfa(name, acc, share, sa, disp, fl, t);
}
static void hook_iat_cfa(void) {
    BYTE *b = (BYTE *)GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)(b + nt->OptionalHeader.DataDirectory[1].VirtualAddress);
    for (; d->Name; d++) {
        if (_stricmp((char *)b + d->Name, "KERNEL32.dll")) continue;
        IMAGE_THUNK_DATA *o = (IMAGE_THUNK_DATA *)(b + d->OriginalFirstThunk), *t = (IMAGE_THUNK_DATA *)(b + d->FirstThunk);
        for (; o->u1.AddressOfData; o++, t++) {
            if (o->u1.Ordinal & IMAGE_ORDINAL_FLAG) continue;
            if (strcmp((char *)((IMAGE_IMPORT_BY_NAME *)(b + o->u1.AddressOfData))->Name, "CreateFileA")) continue;
            DWORD old; orig_cfa = (CFA)t->u1.Function;
            VirtualProtect(&t->u1.Function, 4, PAGE_READWRITE, &old); t->u1.Function = (DWORD)my_cfa; VirtualProtect(&t->u1.Function, 4, old, &old);
            return;
        }
    }
    lg("CreateFileA import not found");
}
BOOL WINAPI DllMain(HINSTANCE hi, DWORD reason, void *x) {
    if (reason == DLL_PROCESS_ATTACH) {
        ff_patch();
        hook_iat_cfa();
        BYTE *f = (BYTE *)GetProcAddress(LoadLibraryA("user32.dll"), "ChangeDisplaySettingsExA"); DWORD o;
        if (f && f[0] == 0x8B && f[1] == 0xFF) {
            VirtualProtect(f - 5, 7, PAGE_EXECUTE_READWRITE, &o);
            f[-5] = 0xE9; *(DWORD *)(f - 4) = (DWORD)((BYTE *)my_cds - f); *(WORD *)f = 0xF9EB;
            VirtualProtect(f - 5, 7, o, &o);
            orig = (CDSX)(f + 2);
            lg("hooked");
            orig_eds = (EDS)hotpatch("EnumDisplaySettingsA", my_eds);
        } else lg("not hooked: %08lx", f ? *(DWORD *)f : 0);
    }
    return TRUE;
}
