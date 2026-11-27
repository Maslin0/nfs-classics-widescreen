// hudfix: Thrash renderer proxy for Need for Speed II SE (Verok's patch).
// Loads the real renderer (Drivers\opengl1\opengl1z.dll by default) and forwards every THRASH_* call.
// Stage 1: logging, to learn how the HUD differs from the 3D world.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include "legend.h"

static FILE *g_log;
static void dlog(const char *fmt, ...) {
    va_list ap; if (!g_log) return;
    va_start(ap, fmt); vfprintf(g_log, fmt, ap); va_end(ap); fputc('\n', g_log); fflush(g_log);
}
static HMODULE g_real;
static FARPROC getp(const char *name) {
    FARPROC p = g_real ? GetProcAddress(g_real, name) : NULL;
    if (!p) dlog("missing %s", name);
    return p;
}
static void load_real(void) {
    if (g_real) return;
    char path[MAX_PATH]; GetModuleFileNameA(GetModuleHandleA("hudfix.dll"), path, MAX_PATH);
    char *s = strrchr(path, '\\'); if (s) *s = 0;
    char log[MAX_PATH]; sprintf(log, "%s\\hudfix.log", path); g_log = fopen(log, "w");
    char ini[MAX_PATH], file[128]; sprintf(ini, "%s\\thrash.ini", path);
    GetPrivateProfileStringA("HUDFIX", "Real", "..\\opengl1\\opengl1z.dll", file, sizeof file, ini);
    char real[MAX_PATH]; sprintf(real, "%s\\%s", path, file);
    // the real driver may look for its own files next to itself
    char rdir[MAX_PATH]; strcpy(rdir, real); s = strrchr(rdir, '\\'); if (s) *s = 0;
    SetDllDirectoryA(rdir);
    g_real = LoadLibraryA(real);
    dlog("real driver %s -> %p", real, g_real);
}

static int g_frame, g_dump, g_ndump;
static long g_cnt[64];
static void dumpv(const char *what, const void *v) {
    const DWORD *d = (const DWORD *)v; const float *f = (const float *)v;
    dlog("  %s v %p: %.1f %.1f %.4f %.4f | %08lx %08lx | %.3f %.3f %.3f %.3f", what, v, f[0], f[1], f[2], f[3], d[4], d[5], f[6], f[7], f[8], f[9]);
}

// ---------------- unstretched 2D ----------------
// The game draws its 2D (menus, HUD) in 640x480 units scaled by W/640 and H/480, i.e. stretched on wide
// screens. 2D primitives are pre-transformed with z = 0 and rhw = 1. Their x is squeezed by
// k = (H/480)/(W/640) towards an anchor: in races each primitive anchors to the left edge, the centre or the
// right edge depending on which third of the screen it sits in (HUD stays at the edges, unstretched); in menus
// (frames without 3D) everything anchors to the centre (4:3 image, black sides).
typedef struct { float x, y, z, rhw; DWORD color, spec; float u, v; } TV;
static int g_W, g_H, g_off, g_noleg;
static int g_frame3d, g_prev3d;          // 3D primitives drawn in this / the previous frame
static float g_k = 1.0f;
static int g_clip_mirror; static float g_clip_anchor;
static BOOL CALLBACK enum_cb(HWND h, LPARAM lp) {
    DWORD pid; GetWindowThreadProcessId(h, &pid);
    if (pid == GetCurrentProcessId() && IsWindowVisible(h)) { *(HWND *)lp = h; return FALSE; }
    return TRUE;
}
static HWND find_game_window(void) { HWND h = NULL; EnumWindows(enum_cb, (LPARAM)&h); return h; }
static void update_k(void) {
    g_k = (g_W > 0 && g_H > 0 && g_W * 3 > g_H * 4) ? (g_H / 480.0f) / (g_W / 640.0f) : 1.0f;
}
static int is2d(const TV *v) { return v->z == 0.0f && v->rhw == 1.0f; }
// Overlay panels drawn over a race (pause menu, ...): a big 2D quad (>= 70% x 40% of the screen). From that quad
// on, the rest of the frame is laid out like a menu (centred 4:3), and the pause menu's yellow-black stripe row
// is continued to both screen edges.
static int g_overlay; static float g_panel_l, g_panel_r;
static int g_clip[4]; static FARPROC g_pclip;        // last clip rectangle given to the real driver
static float anchor_for(float cx) {
    if (!g_prev3d || g_overlay) return g_W * 0.5f;    // menu / overlay panel
    if (cx < g_W / 3.0f) return 0.0f;
    if (cx > g_W * 2.0f / 3.0f) return (float)g_W;
    return g_W * 0.5f;
}
// Top HUD bar in races (640x480 units: y <= 37): the flat-coloured bar background keeps its original stretched
// shape (one continuous bar, like the original), while text and icons are squeezed towards their own bar
// segment: gear box -> left edge, OMEGA/time and POS -> centre of their segment, LAP -> right edge.
static int top_bar_anchor(TV **pv, int n, float cx, float *anchor) {
    float sy = 480.0f / g_H, sx = 640.0f / g_W, ymin = 1e9f, ymax = -1e9f; int flat = 1;
    for (int i = 0; i < n; i++) {
        float y = pv[i]->y * sy; if (y < ymin) ymin = y; if (y > ymax) ymax = y;
        if (pv[i]->u != 0.0f || pv[i]->v != 0.0f) flat = 0;
    }
    float cu = cx * sx;
    if (ymin > 30.0f && !(cu < 170.0f && ymax <= 73.0f)) return 0;    // not the bar / gear box
    if (flat && (ymin <= 0.5f || ymax - ymin <= 5.0f)) return 2;      // bar background: leave stretched
    float au = cu < 170.0f ? 0.0f : cu < 329.0f ? 249.5f : cu < 490.0f ? 409.5f : 640.0f;
    *anchor = au / sx;
    return 1;
}
// copy n vertices, squeezing x if they are 2D; returns 1 if the copies should be used
static int fix_prim(TV **pv, int n, TV *out) {
    if (g_off || g_k >= 0.999f) return 0;
    int all2d = 1; float cx = 0, xmin = 1e9f, xmax = -1e9f, ymin = 1e9f, ymax = -1e9f;
    for (int i = 0; i < n; i++) {
        if (!is2d(pv[i])) all2d = 0;
        cx += pv[i]->x;
        if (pv[i]->x < xmin) xmin = pv[i]->x; if (pv[i]->x > xmax) xmax = pv[i]->x;
        if (pv[i]->y < ymin) ymin = pv[i]->y; if (pv[i]->y > ymax) ymax = pv[i]->y;
    }
    if (!all2d) {
        g_frame3d++;
        if (!g_clip_mirror) return 0;
        for (int i = 0; i < n; i++) { out[i] = *pv[i]; out[i].x = g_clip_anchor + (out[i].x - g_clip_anchor) * g_k; pv[i] = &out[i]; }
        return 1;
    }
    if (!g_overlay && n == 4 && xmax - xmin >= g_W * 0.7f && ymax - ymin >= g_H * 0.4f) {
        g_overlay = 1; g_panel_l = xmin; g_panel_r = xmax;
        static int logged; if (!logged++) dlog("overlay panel %.0f..%.0f x %.0f..%.0f (frame %d)", xmin, xmax, ymin, ymax, g_frame);
    }
    float a;
    if (g_prev3d && !g_overlay) {
        int t = top_bar_anchor(pv, n, cx / n, &a);
        if (t == 2) return 0;
        if (t == 0) a = anchor_for(cx / n);
    } else a = anchor_for(cx / n);
    for (int i = 0; i < n; i++) { out[i] = *pv[i]; out[i].x = a + (out[i].x - a) * g_k; pv[i] = &out[i]; }
    return 1;
}
// pause menu stripe tile: texture area u 0.82..0.96, v 0.89..1.00, one row of tiles at the panel's top
static int is_stripe_tile(TV *const *v) {
    for (int i = 0; i < 4; i++) if (v[i]->u < 0.80f || v[i]->u > 0.98f || v[i]->v < 0.87f || v[i]->v > 1.02f) return 0;
    return 1;
}

#define FWD0(name, n)        __declspec(dllexport) int __stdcall name(void) { static FARPROC p; if (!p) { load_real(); p = getp("_" #name "@0"); } g_cnt[n]++; return ((int (__stdcall *)(void))p)(); }
#define FWD1(name, n)        __declspec(dllexport) int __stdcall name(int a) { static FARPROC p; if (!p) { load_real(); p = getp("_" #name "@4"); } g_cnt[n]++; return ((int (__stdcall *)(int))p)(a); }
#define FWD2(name, n)        __declspec(dllexport) int __stdcall name(int a, int b) { static FARPROC p; if (!p) { load_real(); p = getp("_" #name "@8"); } g_cnt[n]++; return ((int (__stdcall *)(int, int))p)(a, b); }
#define FWD3(name, n)        __declspec(dllexport) int __stdcall name(int a, int b, int c) { static FARPROC p; if (!p) { load_real(); p = getp("_" #name "@12"); } g_cnt[n]++; return ((int (__stdcall *)(int, int, int))p)(a, b, c); }
#define FWD4(name, n)        __declspec(dllexport) int __stdcall name(int a, int b, int c, int d) { static FARPROC p; if (!p) { load_real(); p = getp("_" #name "@16"); } g_cnt[n]++; return ((int (__stdcall *)(int, int, int, int))p)(a, b, c, d); }
#define FWD5(name, n)        __declspec(dllexport) int __stdcall name(int a, int b, int c, int d, int e) { static FARPROC p; if (!p) { load_real(); p = getp("_" #name "@20"); } g_cnt[n]++; return ((int (__stdcall *)(int, int, int, int, int))p)(a, b, c, d, e); }

FWD0(THRASH_about, 0)
FWD0(THRASH_clearwindow, 1)
__declspec(dllexport) int __stdcall THRASH_clip(int a, int b, int c, int d) {
    static FARPROC p; if (!p) { load_real(); p = getp("_THRASH_clip@16"); }
    g_cnt[2]++;
    if (g_dump) dlog("clip %d %d %d %d", a, b, c, d);
    g_clip_mirror = 0;
    if (a == 0 && b == 0 && c >= 320 && d >= 200 && c <= 16384 && d <= 16384 && (c != g_W || d != g_H)) {
        g_W = c; g_H = d; update_k(); dlog("screen from clip %dx%d k=%.3f", g_W, g_H, g_k);
    }
    if (!g_off && g_k < 0.999f && g_prev3d && c - a > 0 && c - a < g_W * 0.9f && d - b < g_H * 0.9f) {
        float an = anchor_for((a + c) * 0.5f);
        g_clip_mirror = 1; g_clip_anchor = an;
        a = (int)(an + (a - an) * g_k); c = (int)(an + (c - an) * g_k + 0.5f);
    }
    g_clip[0] = a; g_clip[1] = b; g_clip[2] = c; g_clip[3] = d; g_pclip = p;
    return ((int (__stdcall *)(int, int, int, int))p)(a, b, c, d);
}
__declspec(dllexport) int __stdcall THRASH_drawline(void *a, void *b) {
    static FARPROC p; if (!p) { load_real(); p = getp("_THRASH_drawline@8"); }
    g_cnt[3]++;
    TV *v[2] = { a, b }, o[2]; fix_prim(v, 2, o);
    return ((int (__stdcall *)(void *, void *))p)(v[0], v[1]);
}
FWD3(THRASH_drawquadmesh, 5)
FWD0(THRASH_flushwindow, 7)
FWD1(THRASH_getstate, 8)
FWD0(THRASH_init, 9)
FWD0(THRASH_is, 10)
FWD0(THRASH_lockwindow, 11)
FWD5(THRASH_readrect, 13)
FWD0(THRASH_restore, 14)
FWD1(THRASH_selectdisplay, 15)
__declspec(dllexport) int __stdcall THRASH_setvideomode(int a, int b, int c) {
    static FARPROC p; if (!p) { load_real(); p = getp("_THRASH_setvideomode@12"); }
    g_cnt[18]++;
    int r = ((int (__stdcall *)(int, int, int))p)(a, b, c);
    dlog("setvideomode %d %d %d -> %d", a, b, c, r);
    if (a >= 320 && a <= 16384 && b >= 200 && b <= 16384) { g_W = a; g_H = b; update_k(); dlog("screen %dx%d k=%.3f", g_W, g_H, g_k); }
    return r;
}
FWD1(THRASH_sync, 19)
__declspec(dllexport) int __stdcall THRASH_talloc(int a, int b, int c, int d, int e) {
    static FARPROC p; if (!p) { load_real(); p = getp("_THRASH_talloc@20"); }
    g_cnt[20]++;
    int r = ((int (__stdcall *)(int, int, int, int, int))p)(a, b, c, d, e);
    return r;
}
__declspec(dllexport) int __stdcall THRASH_treset(void) {
    static FARPROC p; if (!p) { load_real(); p = getp("_THRASH_treset@0"); }
    g_cnt[21]++; legend_reset();
    return ((int (__stdcall *)(void))p)();
}
__declspec(dllexport) int __stdcall THRASH_tupdate(int a, int b, int c) {
    static FARPROC p; if (!p) { load_real(); p = getp("_THRASH_tupdate@12"); }
    g_cnt[22]++;
    return ((int (__stdcall *)(int, int, int))p)(a, b, c);
}
FWD1(THRASH_unlockwindow, 23)
FWD1(THRASH_window, 24)
FWD5(THRASH_writerect, 25)
FWD1(THRASH_tfree, 26)
FWD0(THRASH_idle, 27)
FWD3(THRASH_drawlinemesh, 28)
FWD3(THRASH_drawlinestrip, 29)
FWD1(THRASH_drawpoint, 30)
FWD3(THRASH_drawpointmesh, 31)
FWD2(THRASH_drawpointstrip, 32)
FWD2(THRASH_drawsprite, 33)
FWD3(THRASH_drawspritemesh, 34)
FWD3(THRASH_drawtrifan, 35)
FWD3(THRASH_drawtrimesh, 36)
FWD3(THRASH_drawtristrip, 37)

__declspec(dllexport) int __stdcall THRASH_setstate(int st, int val) {
    static FARPROC p; if (!p) { load_real(); p = getp("_THRASH_setstate@8"); }
    g_cnt[17]++;
    if (g_dump) dlog("setstate %d = %d (0x%x)", st, val, val);
    return ((int (__stdcall *)(int, int))p)(st, val);
}
__declspec(dllexport) int __stdcall THRASH_settexture(int t) {
    static FARPROC p; if (!p) { load_real(); p = getp("_THRASH_settexture@4"); }
    g_cnt[16]++;
    if (g_dump) dlog("settexture %x", t);
    return ((int (__stdcall *)(int))p)(t);
}
__declspec(dllexport) int __stdcall THRASH_drawtri(void *a, void *b, void *c) {
    static FARPROC p; if (!p) { load_real(); p = getp("_THRASH_drawtri@12"); }
    g_cnt[6]++;
    if (g_dump && g_ndump++ < 4000) { dlog("tri"); dumpv("a", a); dumpv("b", b); dumpv("c", c); }
    TV *v[3] = { a, b, c }, o[3]; fix_prim(v, 3, o);
    return ((int (__stdcall *)(void *, void *, void *))p)(v[0], v[1], v[2]);
}
__declspec(dllexport) int __stdcall THRASH_drawquad(void *a, void *b, void *c, void *d) {
    static FARPROC p; if (!p) { load_real(); p = getp("_THRASH_drawquad@16"); }
    g_cnt[4]++;
    if (g_dump && g_ndump++ < 4000) { dlog("quad"); dumpv("a", a); dumpv("b", b); dumpv("c", c); dumpv("d", d); }
    TV *v[4] = { a, b, c, d }, *src[4] = { a, b, c, d }, o[4]; fix_prim(v, 4, o);
    int r = ((int (__stdcall *)(void *, void *, void *, void *))p)(v[0], v[1], v[2], v[3]);
    if (!g_off && g_overlay && g_k < 0.999f && is_stripe_tile(src)) {
        float x0 = 1e9f, x1 = -1e9f, s0 = 1e9f, s1 = -1e9f;
        for (int i = 0; i < 4; i++) {
            if (src[i]->x < x0) x0 = src[i]->x; if (src[i]->x > x1) x1 = src[i]->x;
            if (v[i]->x < s0) s0 = v[i]->x; if (v[i]->x > s1) s1 = v[i]->x;
        }
        float w = s1 - s0; TV c4[4]; int opened = 0;
        typedef int (__stdcall *CLIP)(int, int, int, int);
        for (int dir = -1; dir <= 1; dir += 2) {
            // the game clips to the panel: open the whole screen for the copies, then restore its clip
            if (!opened && g_pclip && !(w < 1.0f || (dir < 0 && x0 > g_panel_l + 1.0f) || (dir > 0 && x1 < g_panel_r - 1.0f))) {
                ((CLIP)g_pclip)(0, 0, g_W, g_H); opened = 1;
            }
            if (w < 1.0f || (dir < 0 && x0 > g_panel_l + 1.0f) || (dir > 0 && x1 < g_panel_r - 1.0f)) continue;
            for (int s = 1; s < 64; s++) {
                float sh = dir * w * s;
                if ((dir < 0 && s1 + sh <= 0.0f) || (dir > 0 && s0 + sh >= (float)g_W)) break;
                for (int i = 0; i < 4; i++) { c4[i] = *v[i]; c4[i].x += sh; }
                ((int (__stdcall *)(void *, void *, void *, void *))p)(&c4[0], &c4[1], &c4[2], &c4[3]);
            }
        }
        if (opened) ((CLIP)g_pclip)(g_clip[0], g_clip[1], g_clip[2], g_clip[3]);
    }
    return r;
}
// test aid: when hudfix.shot exists, save the finished frame (GL back buffer) as hudfix_shot.bmp
static void gl_shot(void) {
    HMODULE gl = GetModuleHandleA("opengl32.dll"); if (!gl || g_W <= 0) return;
    void (__stdcall *rp)(int, int, int, int, unsigned, unsigned, void *) = (void *)GetProcAddress(gl, "glReadPixels");
    void (__stdcall *rb)(unsigned) = (void *)GetProcAddress(gl, "glReadBuffer");
    if (!rp) return;
    int W = g_W, H = g_H, stride = W * 3; unsigned char *buf = malloc(stride * H); if (!buf) return;
    if (rb) rb(0x0405);              // GL_BACK
    rp(0, 0, W, H, 0x80E0, 0x1401, buf);   // GL_BGR, GL_UNSIGNED_BYTE (rows bottom-up, as BMP)
    FILE *f = fopen("hudfix_shot.bmp", "wb");
    if (f) {
        BITMAPFILEHEADER fh = { 0x4D42, sizeof fh + sizeof(BITMAPINFOHEADER) + stride * H, 0, 0, sizeof fh + sizeof(BITMAPINFOHEADER) };
        BITMAPINFOHEADER ih = { sizeof ih, W, H, 1, 24, 0 };
        fwrite(&fh, sizeof fh, 1, f); fwrite(&ih, sizeof ih, 1, f); fwrite(buf, stride * H, 1, f); fclose(f);
    }
    free(buf);
}

__declspec(dllexport) int __stdcall THRASH_pageflip(void) {
    static FARPROC p; if (!p) { load_real(); p = getp("_THRASH_pageflip@0"); }
    g_cnt[12]++;
    g_frame++;
    // menu frames (no 3D): button legend in the right black bar
    if (!g_off && g_W > 0 && g_k < 0.999f && g_frame3d <= 20 && !g_noleg) {
        static FARPROC ta, tu, st, dq;
        if (!ta) { ta = getp("_THRASH_talloc@20"); tu = getp("_THRASH_tupdate@12"); st = getp("_THRASH_settexture@4"); dq = getp("_THRASH_drawquad@16"); }
        legend_draw(g_W, g_H, (g_W - g_H * 4 / 3) / 2, (LEG_talloc)ta, (LEG_tupdate)tu, (LEG_settex)st, (LEG_quad)dq);
    }
    g_prev3d = g_frame3d > 20; g_frame3d = 0; g_overlay = 0;
    if (g_frame % 30 == 1) {
        g_off = GetFileAttributesA("hudfix.off") != INVALID_FILE_ATTRIBUTES;
        g_noleg = GetFileAttributesA("hudfix.nolegend") != INVALID_FILE_ATTRIBUTES;
        if (!g_W) {   // video mode not seen: use the game window's client size
            HWND h = find_game_window(); RECT r;
            if (h && GetClientRect(h, &r) && r.right >= 320) { g_W = r.right; g_H = r.bottom; update_k(); dlog("screen from window %dx%d k=%.3f", g_W, g_H, g_k); }
        }
    }
    if (g_dump) { g_dump = 0; dlog("==== end of dumped frame %d", g_frame); }
    if (GetFileAttributesA("hudfix.dump") != INVALID_FILE_ATTRIBUTES) { DeleteFileA("hudfix.dump"); g_dump = 1; g_ndump = 0; dlog("==== dumping frame %d", g_frame + 1); }
    if (g_frame % 10 == 0 && GetFileAttributesA("hudfix.shot") != INVALID_FILE_ATTRIBUTES) { DeleteFileA("hudfix.shot"); gl_shot(); }
    if (g_frame % 300 == 0) dlog("frame %d: quad %ld tri %ld setstate %ld settex %ld lock %ld writerect %ld clear %ld", g_frame, g_cnt[4], g_cnt[6], g_cnt[17], g_cnt[16], g_cnt[11], g_cnt[25], g_cnt[1]);
    return ((int (__stdcall *)(void))p)();
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID r) { return TRUE; }
