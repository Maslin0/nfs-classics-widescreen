// wsfix: Thrash renderer proxy for NFS Porsche Unleashed (Verok's patch 1.06).
// Loads the real renderer named in thrash.ini [WSFIX] Real= and forwards all calls (naked jump stubs).
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include "wsfix_names.h"
FARPROC g_fn[NFN];
long g_cnt[NFN];
#include "wsfix_stubs.h"

static FILE *g_log; static char g_dir[MAX_PATH];
static void dlog(const char *fmt, ...) { va_list ap; if (!g_log) return; va_start(ap, fmt); vfprintf(g_log, fmt, ap); va_end(ap); fputc(10, g_log); fflush(g_log); }
static int g_frame, g_dump, g_ndump;
static int g_clipw, g_cliph, g_menu_off;
static int exists(const char *n) { char p[MAX_PATH]; wsprintfA(p, "%s\\..\\..\\%s", g_dir, n); return GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES; }
static void delf(const char *n) { char p[MAX_PATH]; wsprintfA(p, "%s\\..\\..\\%s", g_dir, n); DeleteFileA(p); }
static void dumpv(const char *w, const void *v) {
    const float *f = v; const DWORD *d = v;
    dlog("  %s %.1f %.1f %.5f %.5f | %08lx %08lx | %.4f %.4f %.4f %.4f", w, f[0], f[1], f[2], f[3], d[4], d[5], f[6], f[7], f[8], f[9]);
}
#define REAL(ix, T) ((T)g_fn[ix])
__declspec(dllexport) int __stdcall THRASH_setvideomode(int a, int b, int c) {
    g_cnt[IX_setvideomode_12]++;
    int r = REAL(IX_setvideomode_12, int (__stdcall *)(int, int, int))(a, b, c);
    dlog("frame %d setvideomode %d %d %d -> %d", g_frame, a, b, c, r);
    return r;
}
__declspec(dllexport) int __stdcall THRASH_window(int a) {
    g_cnt[IX_window_4]++;
    int r = REAL(IX_window_4, int (__stdcall *)(int))(a);
    if (g_ndump < 50) dlog("frame %d window %08x -> %d", g_frame, a, r);
    return r;
}
__declspec(dllexport) int __stdcall THRASH_clip(int a, int b, int c, int d) {
    g_cnt[IX_clip_16]++;
    if (g_dump) dlog("clip %d %d %d %d", a, b, c, d);
    if (a == 0 && b == 0 && c > g_clipw) { g_clipw = c; g_cliph = d; }
    return REAL(IX_clip_16, int (__stdcall *)(int, int, int, int))(a, b, c, d);
}
__declspec(dllexport) int __stdcall THRASH_drawquad(void *a, void *b, void *c, void *d) {
    g_cnt[IX_drawquad_16]++;
    if (g_dump && g_ndump++ < 3000) { dlog("quad"); dumpv("a", a); dumpv("b", b); dumpv("c", c); dumpv("d", d); }
    return REAL(IX_drawquad_16, int (__stdcall *)(void *, void *, void *, void *))(a, b, c, d);
}
__declspec(dllexport) int __stdcall THRASH_drawtri(void *a, void *b, void *c) {
    g_cnt[IX_drawtri_12]++;
    if (g_dump && g_ndump++ < 3000) { dlog("tri"); dumpv("a", a); dumpv("b", b); dumpv("c", c); }
    return REAL(IX_drawtri_12, int (__stdcall *)(void *, void *, void *))(a, b, c);
}
static void hexd(const char *w, const void *p, int n) {
    char b[512]; int k = 0; const DWORD *d = p; const float *f = p;
    for (int i = 0; i < n; i++) k += sprintf(b + k, "%08lx(%.2f) ", d[i], f[i]);
    dlog("  %s %p: %s", w, p, b);
}
__declspec(dllexport) int __stdcall THRASH_drawtrimesh(int a, int b, int c) {
    g_cnt[IX_drawtrimesh_12]++;
    if (g_dump && g_ndump++ < 60) { dlog("trimesh %08x %08x %08x", a, b, c); if (a > 0x10000) hexd("a", (void *)a, 12); if (b > 0x10000) hexd("b", (void *)b, 24); if (c > 0x10000) hexd("c", (void *)c, 12); }
    return REAL(IX_drawtrimesh_12, int (__stdcall *)(int, int, int))(a, b, c);
}
__declspec(dllexport) int __stdcall THRASH_drawquadmesh(int a, int b, int c) {
    g_cnt[IX_drawquadmesh_12]++;
    if (g_dump && g_ndump++ < 60) { dlog("quadmesh %08x %08x %08x", a, b, c); if (a > 0x10000) hexd("a", (void *)a, 12); if (b > 0x10000) hexd("b", (void *)b, 24); if (c > 0x10000) hexd("c", (void *)c, 12); }
    return REAL(IX_drawquadmesh_12, int (__stdcall *)(int, int, int))(a, b, c);
}
// ---------------- 4:3 menus ----------------
// The front end runs in a 640x480 Thrash mode which the driver stretches to the whole (wide) window.
// Before each page flip of such a frame, the finished image is copied into an offscreen renderbuffer and
// blitted back into a centred 4:3 rectangle, with black bars on the sides. Races (wide modes) are untouched.
#define GL_VIEWPORT 0x0BA2
#define GL_SCISSOR_TEST 0x0C11
#define GL_COLOR_BUFFER_BIT 0x4000
#define GL_COLOR_CLEAR_VALUE 0x0C22
#define GL_COLOR_WRITEMASK 0x0C23
#define GL_LINEAR 0x2601
#define GL_FRAMEBUFFER 0x8D40
#define GL_READ_FRAMEBUFFER 0x8CA8
#define GL_DRAW_FRAMEBUFFER 0x8CA9
#define GL_RENDERBUFFER 0x8D41
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_RGBA8 0x8058
#define GL_READ_FRAMEBUFFER_BINDING 0x8CAA
#define GL_DRAW_FRAMEBUFFER_BINDING 0x8CA6
#define GL_READ_BUFFER 0x0C02
#define GL_DRAW_BUFFER 0x0C01
typedef void (__stdcall *PGetI)(unsigned, int *);
typedef void (__stdcall *PGetF)(unsigned, float *);
typedef unsigned char (__stdcall *PIsEn)(unsigned);
typedef void (__stdcall *PEn)(unsigned);
typedef void (__stdcall *PClear)(unsigned);
typedef void (__stdcall *PClearColor)(float, float, float, float);
typedef void (__stdcall *PColorMask)(unsigned char, unsigned char, unsigned char, unsigned char);
typedef void (__stdcall *PGen)(int, unsigned *);
typedef void (__stdcall *PBind)(unsigned, unsigned);
typedef void (__stdcall *PRbStorage)(unsigned, unsigned, int, int);
typedef void (__stdcall *PFbRb)(unsigned, unsigned, unsigned, unsigned);
typedef void (__stdcall *PBlit)(int, int, int, int, int, int, int, int, unsigned, unsigned);
typedef void (__stdcall *PBuf)(unsigned);
static struct {
    int ok; PGetI GetIntegerv; PGetF GetFloatv; PIsEn IsEnabled; PEn Enable, Disable; PClear Clear; PClearColor ClearColor;
    PColorMask ColorMask; PGen GenFramebuffers, GenRenderbuffers; PBind BindFramebuffer, BindRenderbuffer;
    PRbStorage RenderbufferStorage; PFbRb FramebufferRenderbuffer; PBlit BlitFramebuffer; PBuf ReadBuffer, DrawBuffer;
} gl;
static unsigned g_fbo, g_rb; static int g_rbw, g_rbh;
static void *glp(const char *n) {
    void *p = (void *)GetProcAddress(GetModuleHandleA("opengl32.dll"), n);
    if (!p) { PROC (__stdcall *wgp)(const char *) = (void *)GetProcAddress(GetModuleHandleA("opengl32.dll"), "wglGetProcAddress"); if (wgp) p = (void *)wgp(n); }
    return p;
}
static int gl_init(void) {
    if (gl.ok) return gl.ok > 0;
    if (!GetModuleHandleA("opengl32.dll")) return 0;
    PROC (__stdcall *gcc)(void) = (void *)GetProcAddress(GetModuleHandleA("opengl32.dll"), "wglGetCurrentContext");
    if (!gcc || !gcc()) return 0;
    gl.GetIntegerv = glp("glGetIntegerv"); gl.GetFloatv = glp("glGetFloatv"); gl.IsEnabled = glp("glIsEnabled");
    gl.Enable = glp("glEnable"); gl.Disable = glp("glDisable"); gl.Clear = glp("glClear"); gl.ClearColor = glp("glClearColor");
    gl.ColorMask = glp("glColorMask"); gl.ReadBuffer = glp("glReadBuffer"); gl.DrawBuffer = glp("glDrawBuffer");
    gl.GenFramebuffers = glp("glGenFramebuffers"); gl.GenRenderbuffers = glp("glGenRenderbuffers");
    gl.BindFramebuffer = glp("glBindFramebuffer"); gl.BindRenderbuffer = glp("glBindRenderbuffer");
    gl.RenderbufferStorage = glp("glRenderbufferStorage"); gl.FramebufferRenderbuffer = glp("glFramebufferRenderbuffer");
    gl.BlitFramebuffer = glp("glBlitFramebuffer");
    gl.ok = (gl.GenFramebuffers && gl.BlitFramebuffer && gl.RenderbufferStorage) ? 1 : -1;
    dlog("gl init %d", gl.ok);
    return gl.ok > 0;
}
static void pillarbox(void) {
    if (!gl_init()) return;
    int rfb, dfb, vp[4], rbuf, dbuf; float cc[4]; int cm[4];
    gl.GetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &rfb); gl.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &dfb);
    gl.GetIntegerv(GL_READ_BUFFER, &rbuf); gl.GetIntegerv(GL_DRAW_BUFFER, &dbuf);
    // the area the frame was drawn into: the full window client area
    RECT rc; HWND w = WindowFromDC(((HDC (__stdcall *)(void))GetProcAddress(GetModuleHandleA("opengl32.dll"), "wglGetCurrentDC"))());
    if (!w || !GetClientRect(w, &rc)) return;
    int W = rc.right, H = rc.bottom; if (W <= 0 || H <= 0) return;
    int w43 = H * 4 / 3; if (w43 >= W - 2) return;
    int x0 = (W - w43) / 2;
    gl.GetIntegerv(GL_VIEWPORT, vp);
    if (!g_fbo || g_rbw != W || g_rbh != H) {
        if (!g_fbo) { gl.GenFramebuffers(1, &g_fbo); gl.GenRenderbuffers(1, &g_rb); }
        gl.BindRenderbuffer(GL_RENDERBUFFER, g_rb); gl.RenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, W, H);
        gl.BindFramebuffer(GL_FRAMEBUFFER, g_fbo); gl.FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, g_rb);
        g_rbw = W; g_rbh = H; dlog("pillarbox fbo %dx%d (dfb %d dbuf %x vp %d %d %d %d)", W, H, dfb, dbuf, vp[0], vp[1], vp[2], vp[3]);
    }
    unsigned char sc = gl.IsEnabled(GL_SCISSOR_TEST); if (sc) gl.Disable(GL_SCISSOR_TEST);
    gl.GetFloatv(GL_COLOR_CLEAR_VALUE, cc); gl.GetIntegerv(GL_COLOR_WRITEMASK, cm);
    // window -> fbo (full), clear window, fbo -> centred 4:3
    gl.BindFramebuffer(GL_READ_FRAMEBUFFER, dfb); gl.ReadBuffer(dbuf);
    gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, g_fbo); gl.DrawBuffer(GL_COLOR_ATTACHMENT0);
    gl.BlitFramebuffer(0, 0, W, H, 0, 0, W, H, GL_COLOR_BUFFER_BIT, 0x2600);
    gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, dfb); gl.DrawBuffer(dbuf);
    gl.ColorMask(1, 1, 1, 1); gl.ClearColor(0, 0, 0, 1); gl.Clear(GL_COLOR_BUFFER_BIT);
    gl.BindFramebuffer(GL_READ_FRAMEBUFFER, g_fbo); gl.ReadBuffer(GL_COLOR_ATTACHMENT0);
    gl.BlitFramebuffer(0, 0, W, H, x0, 0, x0 + w43, H, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    // restore
    gl.BindFramebuffer(GL_READ_FRAMEBUFFER, rfb); gl.ReadBuffer(rbuf);
    gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, dfb); gl.DrawBuffer(dbuf);
    gl.ClearColor(cc[0], cc[1], cc[2], cc[3]); gl.ColorMask((unsigned char)cm[0], (unsigned char)cm[1], (unsigned char)cm[2], (unsigned char)cm[3]);
    if (sc) gl.Enable(GL_SCISSOR_TEST);
}

__declspec(dllexport) int __stdcall THRASH_pageflip(void) {
    g_cnt[IX_pageflip_0]++; g_frame++;
    if (g_frame % 30 == 1) g_menu_off = exists("wsfix.off");
    // front-end frames: the game clips to a 4:3 logical screen (640x480)
    if (!g_menu_off && g_clipw > 0 && g_clipw * 3 == g_cliph * 4) pillarbox();
    g_clipw = g_cliph = 0;
    if (g_dump) { g_dump = 0; dlog("==== end dump"); }
    if (g_frame % 10 == 0 && exists("wsfix.dump")) { delf("wsfix.dump"); g_dump = 1; g_ndump = 0; dlog("==== dump frame %d", g_frame + 1); }
    if (g_frame % 600 == 0) {
        char b[2048]; int n = 0;
        for (int i = 0; i < NFN; i++) if (g_cnt[i]) n += wsprintfA(b + n, "%s=%ld ", g_names[i] + 8, g_cnt[i]);
        dlog("frame %d: %s", g_frame, b);
    }
    return REAL(IX_pageflip_0, int (__stdcall *)(void))();
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, void *x) {
    if (r == DLL_PROCESS_ATTACH) {
        GetModuleFileNameA(h, g_dir, MAX_PATH); *strrchr(g_dir, 92) = 0;
        char p[MAX_PATH], ini[MAX_PATH], file[128];
        wsprintfA(p, "%s\\wsfix.log", g_dir); g_log = fopen(p, "w");
        wsprintfA(ini, "%s\\thrash.ini", g_dir);
        GetPrivateProfileStringA("WSFIX", "Real", "..\\opengl3\\opengl3z.dll", file, sizeof file, ini);
        wsprintfA(p, "%s\\%s", g_dir, file);
        char rd[MAX_PATH]; lstrcpyA(rd, p); *strrchr(rd, 92) = 0; SetDllDirectoryA(rd);
        HMODULE m = LoadLibraryA(p);
        dlog("real %s -> %p", p, m);
        for (int i = 0; i < NFN; i++) { g_fn[i] = m ? GetProcAddress(m, g_names[i]) : 0; if (!g_fn[i]) dlog("missing %s", g_names[i]); }
    }
    return TRUE;
}
