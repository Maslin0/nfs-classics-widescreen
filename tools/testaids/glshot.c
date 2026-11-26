// Test aid (ASI, loaded by the Ultimate ASI Loader): when a file "glshot.req" appears in the game folder,
// save the next OpenGL frame to glshot.bmp. Hooks gdi32!SwapBuffers by hot-patching.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef BOOL (WINAPI *SB)(HDC);
static char g_req[MAX_PATH], g_bmp[MAX_PATH], g_log[MAX_PATH];
static SB orig, orig2, orig4; typedef BOOL (WINAPI *SLB)(HDC, UINT); static SLB orig3; static int nframes;
static void lg(const char *m, unsigned v) { FILE *f = fopen(g_log, "a"); if (f) { fprintf(f, "%s %08x%c", m, v, 10); fclose(f); } }
static void shot(HDC dc) {
    HMODULE gl = GetModuleHandleA("opengl32.dll"); if (!gl) return;
    void (WINAPI *rp)(int, int, int, int, unsigned, unsigned, void *) = (void *)GetProcAddress(gl, "glReadPixels");
    void (WINAPI *rb)(unsigned) = (void *)GetProcAddress(gl, "glReadBuffer");
    HWND h = WindowFromDC(dc); RECT r; if (!h || !GetClientRect(h, &r)) return;
    int W = r.right, H = r.bottom, stride = (W * 3 + 3) & ~3; unsigned char *buf = malloc(stride * H); if (!buf || !rp) return;
    if (rb) rb(0x0405);
    rp(0, 0, W, H, 0x80E0, 0x1401, buf);
    FILE *f = fopen(g_bmp, "wb");
    if (f) {
        BITMAPFILEHEADER fh = { 0x4D42, sizeof fh + sizeof(BITMAPINFOHEADER) + stride * H, 0, 0, sizeof fh + sizeof(BITMAPINFOHEADER) };
        BITMAPINFOHEADER ih = { sizeof ih, W, H, 1, 24, 0 };
        fwrite(&fh, sizeof fh, 1, f); fwrite(&ih, sizeof ih, 1, f); fwrite(buf, stride * H, 1, f); fclose(f);
    }
    free(buf);
}
static BOOL WINAPI my_swap(HDC dc) {
    if (++nframes % 300 == 1) lg("gframe", nframes);
    if (GetFileAttributesA(g_req) != INVALID_FILE_ATTRIBUTES) { DeleteFileA(g_req); shot(dc); }
    return orig(dc);
}
static void *hook2(const char *mod, const char *fn, void *dst) {
    BYTE *p = (BYTE *)GetProcAddress(LoadLibraryA(mod), fn); DWORD o;
    if (!p) return 0;
    if (p[0] == 0xFF && p[1] == 0x25) { p = **(BYTE ***)(p + 2); }   // follow import stub jmp [x]
    lg(fn, *(DWORD *)p);
    if (p[0] == 0xB8) {                                               // "mov eax, imm32" prologue: 5-byte detour + trampoline
        BYTE *t = VirtualAlloc(0, 16, MEM_COMMIT, PAGE_EXECUTE_READWRITE);
        memcpy(t, p, 5); t[5] = 0xE9; *(DWORD *)(t + 6) = (DWORD)((p + 5) - (t + 10));
        VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &o);
        p[0] = 0xE9; *(DWORD *)(p + 1) = (DWORD)((BYTE *)dst - (p + 5));
        VirtualProtect(p, 5, o, &o);
        lg("detoured", (DWORD)p); return t;
    }
    if (p[0] != 0x8B || p[1] != 0xFF) return 0;                       // needs a hot-patchable prologue
    VirtualProtect(p - 5, 7, PAGE_EXECUTE_READWRITE, &o);
    p[-5] = 0xE9; *(DWORD *)(p - 4) = (DWORD)((BYTE *)dst - p);
    *(WORD *)p = 0xF9EB;                                              // jmp short -5
    VirtualProtect(p - 5, 7, o, &o);
    lg("hooked", (DWORD)p); return p + 2;
}
static BOOL WINAPI my_full(HDC dc) {
    if (++nframes % 300 == 1) lg("fframe", nframes);
    if (GetFileAttributesA(g_req) != INVALID_FILE_ATTRIBUTES) { DeleteFileA(g_req); shot(dc); }
    return orig4(dc);
}
static BOOL WINAPI my_wsb(HDC dc) {
    if (++nframes % 300 == 1) lg("wframe", nframes);
    if (GetFileAttributesA(g_req) != INVALID_FILE_ATTRIBUTES) { DeleteFileA(g_req); shot(dc); }
    return orig2(dc);
}
static BOOL WINAPI my_wslb(HDC dc, UINT pl) {
    if (++nframes % 300 == 1) lg("lframe", nframes);
    if (GetFileAttributesA(g_req) != INVALID_FILE_ATTRIBUTES) { DeleteFileA(g_req); shot(dc); }
    return orig3(dc, pl);
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, void *x) {
    if (r == DLL_PROCESS_ATTACH) {
        char d[MAX_PATH]; GetModuleFileNameA(NULL, d, MAX_PATH); *strrchr(d, 92) = 0;
        wsprintfA(g_req, "%s%cglshot.req", d, 92); wsprintfA(g_bmp, "%s%cglshot.bmp", d, 92); wsprintfA(g_log, "%s%cglshot.log", d, 92);
        orig = hook2("gdi32.dll", "SwapBuffers", my_swap);
        orig4 = hook2("gdi32full.dll", "SwapBuffers", my_full);
        orig2 = hook2("opengl32.dll", "wglSwapBuffers", my_wsb);
        orig3 = hook2("opengl32.dll", "wglSwapLayerBuffers", my_wslb);
    }
    return TRUE;
}
