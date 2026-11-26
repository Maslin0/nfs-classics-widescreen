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
static void btn_tri(const float *a, const float *b, const float *c);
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
    g_cnt[IX_drawquad_16]++; btn_tri(a, b, c); btn_tri(a, c, d);
    if (g_dump && g_ndump++ < 3000) { dlog("quad"); dumpv("a", a); dumpv("b", b); dumpv("c", c); dumpv("d", d); }
    return REAL(IX_drawquad_16, int (__stdcall *)(void *, void *, void *, void *))(a, b, c, d);
}
__declspec(dllexport) int __stdcall THRASH_drawtri(void *a, void *b, void *c) {
    g_cnt[IX_drawtri_12]++; btn_tri(a, b, c);
    if (g_dump && g_ndump++ < 3000) { dlog("tri"); dumpv("a", a); dumpv("b", b); dumpv("c", c); }
    return REAL(IX_drawtri_12, int (__stdcall *)(void *, void *, void *))(a, b, c);
}
static void hexd(const char *w, const void *p, int n) {
    char b[512]; int k = 0; const DWORD *d = p; const float *f = p;
    for (int i = 0; i < n; i++) k += sprintf(b + k, "%08lx(%.2f) ", d[i], f[i]);
    dlog("  %s %p: %s", w, p, b);
}
// ---------------- front-end button finder (for padnav.asi) ----------------
// Menu buttons (GOTOBUTTON, combo boxes) are drawn as boxes in 0xFFBC0000 (normal) / 0xFFFFBB00 (under the
// cursor). Their triangles are collected per front-end frame and merged into rectangles (640x480 units);
// thin pieces (connecting stems, outlines) are left out so neighbouring buttons stay separate.
typedef struct { float x0, y0, x1, y1; int hover; } BRECT;
static BRECT g_cur[64], g_pub[64]; static int g_ncur, g_npub, g_pubframe, g_pubmenu;
static CRITICAL_SECTION g_bcs; static int g_bcs_init;
static int g_bar, g_barcur;   // front-end bottom bar (full-width strip at y 456..480) seen in this frame
static int btn_col(DWORD c) { return c == 0xFFBC0000 ? 1 : c == 0xFFFFBB00 ? 2 : 0; }
// open drop-down list (combo box): panel in a 0xFFFFBB00 -> 0xB282A8B0 gradient, rows = transparent 14-px strips
static float g_lx0, g_ly0, g_lx1, g_ly1; static int g_list;
static BRECT g_rows[48]; static int g_nrows;
// race pause menu: panel in a 0xB2FEDD81 -> 0x8082A8B0 gradient; its items are white text lines below the title
static float g_px0, g_py0, g_px1, g_py1; static int g_pause;
static void btn_tri(const float *a, const float *b, const float *c) {
    DWORD ca = *(const DWORD *)(a + 4), cb = *(const DWORD *)(b + 4), cc = *(const DWORD *)(c + 4);
    float x0 = min(a[0], min(b[0], c[0])), x1 = max(a[0], max(b[0], c[0])), y0 = min(a[1], min(b[1], c[1])), y1 = max(a[1], max(b[1], c[1]));
    if (x0 <= 1.0f && x1 >= 639.0f && x1 <= 641.0f && y0 >= 450.0f && y1 >= 478.0f && y1 <= 481.0f) g_barcur = 1;
    int grad = (ca == 0xFFFFBB00 || cb == 0xFFFFBB00 || cc == 0xFFFFBB00) && (ca == 0xB282A8B0 || cb == 0xB282A8B0 || cc == 0xB282A8B0);
    if (grad && x1 - x0 > 40.0f && y1 - y0 > 30.0f) {
        if (!g_list) { g_lx0 = x0; g_ly0 = y0; g_lx1 = x1; g_ly1 = y1; g_list = 1; g_nrows = 0; }
        else { if (x0 < g_lx0) g_lx0 = x0; if (y0 < g_ly0) g_ly0 = y0; if (x1 > g_lx1) g_lx1 = x1; if (y1 > g_ly1) g_ly1 = y1; }
        return;
    }
    int pgrad = (ca == 0xB2FEDD81 || cb == 0xB2FEDD81 || cc == 0xB2FEDD81) && (ca == 0x8082A8B0 || cb == 0x8082A8B0 || cc == 0x8082A8B0);
    if (pgrad && x1 - x0 > 60.0f && y1 - y0 > 60.0f) {
        if (!g_pause) { g_px0 = x0; g_py0 = y0; g_px1 = x1; g_py1 = y1; g_pause = 1; g_nrows = 0; }
        else { if (x0 < g_px0) g_px0 = x0; if (y0 < g_py0) g_py0 = y0; if (x1 > g_px1) g_px1 = x1; if (y1 > g_py1) g_py1 = y1; }
        return;
    }
    if (g_pause && !g_list && (ca >> 24) == 0xFF && cb == ca && cc == ca && x0 >= g_px0 && x1 <= g_px1 && y1 <= g_py1
        && y0 > g_py0 + (g_py1 - g_py0) * 0.15f && y1 - y0 < 40.0f) {
        for (int i = 0; i < g_nrows; i++)
            if (y0 < g_rows[i].y1 + 2 && y1 > g_rows[i].y0 - 2) {
                if (x0 < g_rows[i].x0) g_rows[i].x0 = x0; if (x1 > g_rows[i].x1) g_rows[i].x1 = x1;
                if (y0 < g_rows[i].y0) g_rows[i].y0 = y0; if (y1 > g_rows[i].y1) g_rows[i].y1 = y1;
                return;
            }
        if (g_nrows < 48) { BRECT r = { x0, y0, x1, y1, 0 }; g_rows[g_nrows++] = r; }
        return;
    }
    if (g_list && ca == cb && cb == cc && x0 >= g_lx0 - 1 && x1 <= g_lx1 + 1 && y0 >= g_ly0 - 1 && y1 <= g_ly1 + 1
        && y1 - y0 >= 8.0f && y1 - y0 <= 24.0f && x1 - x0 > (g_lx1 - g_lx0) * 0.6f) {
        for (int i = 0; i < g_nrows; i++)
            if (y0 < g_rows[i].y1 - 1 && y1 > g_rows[i].y0 + 1) {
                if (x0 < g_rows[i].x0) g_rows[i].x0 = x0; if (x1 > g_rows[i].x1) g_rows[i].x1 = x1;
                if (y0 < g_rows[i].y0) g_rows[i].y0 = y0; if (y1 > g_rows[i].y1) g_rows[i].y1 = y1;
                return;
            }
        if (g_nrows < 48) { BRECT r = { x0, y0, x1, y1, 0 }; g_rows[g_nrows++] = r; }
        return;
    }
    int ka = btn_col(ca), kb = btn_col(cb), kc = btn_col(cc);
    if (!ka || !kb || !kc) return;
    if (x1 - x0 < 6.0f || y1 - y0 < 6.0f || x0 < -2.0f || x1 > 642.0f) return;
    int hv = ka == 2 || kb == 2 || kc == 2;
    for (int i = 0; i < g_ncur; i++) {           // merge with an overlapping / touching rectangle
        BRECT *r = &g_cur[i];
        if (x0 <= r->x1 + 1.0f && x1 >= r->x0 - 1.0f && y0 <= r->y1 + 1.0f && y1 >= r->y0 - 1.0f) {
            if (x0 < r->x0) r->x0 = x0; if (x1 > r->x1) r->x1 = x1; if (y0 < r->y0) r->y0 = y0; if (y1 > r->y1) r->y1 = y1;
            r->hover |= hv; return;
        }
    }
    if (g_ncur < 64) { BRECT r = { x0, y0, x1, y1, hv }; g_cur[g_ncur++] = r; }
}
static void btn_mesh(int n, int per, const float *v, const int *ix) {
    for (int i = 0; i < n; i++) {
        const int *q = ix + i * per;
        btn_tri(v + q[0] * 8, v + q[1] * 8, v + q[2] * 8);
        if (per == 4) btn_tri(v + q[0] * 8, v + q[2] * 8, v + q[3] * 8);
    }
}
static void btn_frame_end(int menu) {
    g_bar = menu && g_barcur; g_barcur = 0;
    if (!g_bcs_init) { InitializeCriticalSection(&g_bcs); g_bcs_init = 1; }
    EnterCriticalSection(&g_bcs);
    g_npub = 0;
    if ((g_list || g_pause) && g_nrows > 0) {   // a list / pause menu is open: only its rows can be chosen
        for (int i = 0; i < g_nrows && g_npub < 64; i++) {
            BRECT r = g_rows[i];
            if (g_pause) { float cx = (r.x0 + r.x1) * 0.5f, hw = (r.y1 - r.y0) * 3.0f; r.x0 = cx - hw; r.x1 = cx + hw; }   // text -> button width
            g_pub[g_npub++] = r;
        }
        g_pubframe = g_frame; g_pubmenu = menu ? 2 : 0; g_ncur = 0; g_list = 0; g_pause = 0; g_nrows = 0;
        LeaveCriticalSection(&g_bcs); return;
    }
    g_list = 0; g_pause = 0; g_nrows = 0;
    for (int i = 0; i < g_ncur; i++) {
        BRECT *r = &g_cur[i]; float w = r->x1 - r->x0, h = r->y1 - r->y0;
        float sc = menu || g_cliph <= 0 ? 1.0f : g_cliph / 480.0f;   // race frames are in screen pixels
        if (w >= 24.0f * sc && h >= 8.0f * sc && h <= 32.0f * sc && g_npub < 64) g_pub[g_npub++] = *r;
    }
    g_pubframe = g_frame; g_pubmenu = menu; g_ncur = 0;
    LeaveCriticalSection(&g_bcs);
}
// padnav.asi calls this: copies up to max rectangles {x0,y0,x1,y1,hover} (floats/int), returns the count;
// *menu = 1 when the last frame was a front-end (640x480) frame, *frame = frame counter.
__declspec(dllexport) int __stdcall WSFIX_Buttons(BRECT *out, int max, int *menu, int *frame) {
    if (!g_bcs_init) return 0;
    EnterCriticalSection(&g_bcs);
    int n = g_npub < max ? g_npub : max;
    for (int i = 0; i < n; i++) out[i] = g_pub[i];
    if (menu) *menu = g_pubmenu; if (frame) *frame = g_pubframe;
    LeaveCriticalSection(&g_bcs);
    return n;
}

// dump aid: bounding box and colours of a mesh (vertex: x y z rhw colour spec u v, 32 bytes; int indices)
static void mesh_info(const char *k, int n, int per, const float *v, const int *ix) {
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f; DWORD col[4]; int nc = 0;
    for (int i = 0; i < n * per; i++) {
        const float *q = v + ix[i] * 8; DWORD c = *(const DWORD *)(q + 4);
        if (q[0] < x0) x0 = q[0]; if (q[0] > x1) x1 = q[0]; if (q[1] < y0) y0 = q[1]; if (q[1] > y1) y1 = q[1];
        int j; for (j = 0; j < nc && col[j] != c; j++); if (j == nc && nc < 4) col[nc++] = c;
    }
    dlog("%s n %d box %.1f..%.1f x %.1f..%.1f z %.3f cols %08lx %08lx %08lx %08lx", k, n, x0, x1, y0, y1, v[ix[0] * 8 + 2],
         nc > 0 ? col[0] : 0, nc > 1 ? col[1] : 0, nc > 2 ? col[2] : 0, nc > 3 ? col[3] : 0);
}
__declspec(dllexport) int __stdcall THRASH_drawtrimesh(int a, int b, int c) {
    if (a > 0 && a < 20000 && b > 0x10000 && c > 0x10000) btn_mesh(a, 3, (const float *)b, (const int *)c);
    if (g_dump && g_ndump < 3000 && a > 0 && a < 10000 && b > 0x10000 && c > 0x10000) { g_ndump++; mesh_info("trimesh", a, 3, (const float *)b, (const int *)c); }
    g_cnt[IX_drawtrimesh_12]++;
    if (0) { dlog("trimesh %08x %08x %08x", a, b, c); if (a > 0x10000) hexd("a", (void *)a, 12); if (b > 0x10000) hexd("b", (void *)b, 24); if (c > 0x10000) hexd("c", (void *)c, 12); }
    return REAL(IX_drawtrimesh_12, int (__stdcall *)(int, int, int))(a, b, c);
}
__declspec(dllexport) int __stdcall THRASH_drawquadmesh(int a, int b, int c) {
    if (a > 0 && a < 20000 && b > 0x10000 && c > 0x10000) btn_mesh(a, 4, (const float *)b, (const int *)c);
    if (g_dump && g_ndump < 3000 && a > 0 && a < 10000 && b > 0x10000 && c > 0x10000) { g_ndump++; mesh_info("quadmesh", a, 4, (const float *)b, (const int *)c); }
    g_cnt[IX_drawquadmesh_12]++;
    if (0) { dlog("quadmesh %08x %08x %08x", a, b, c); if (a > 0x10000) hexd("a", (void *)a, 12); if (b > 0x10000) hexd("b", (void *)b, 24); if (c > 0x10000) hexd("c", (void *)c, 12); }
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
// ---------------- gamepad button badges on the bottom bar ----------------
// A/B/X/Y badges (Xbox colours) drawn with GDI into a texture once, then copied onto the front end's bottom bar:
// B over the "back" arrow, X before RACE, Y over the "options" icon (what padnav.asi maps to those buttons).
// Off with the file wsfix.noicons next to nfs5.exe.
#define GL_TEXTURE_2D 0x0DE1
#define GL_TEXTURE_BINDING_2D 0x8069
#define GL_FRAMEBUFFER_BINDING 0x8CA6
typedef void (__stdcall *PGenTex)(int, unsigned *);
typedef void (__stdcall *PBindTex)(unsigned, unsigned);
typedef void (__stdcall *PTexParam)(unsigned, unsigned, int);
typedef void (__stdcall *PTexImg)(unsigned, int, int, int, int, int, unsigned, unsigned, const void *);
typedef void (__stdcall *PFbTex)(unsigned, unsigned, unsigned, unsigned, int);
static unsigned g_itex, g_ifbo; static int g_icons = 0;   // 0 not tried, 1 ready, -1 failed
#define BADGE 64
static void make_badges(void) {
    PGenTex GenTextures = glp("glGenTextures"); PBindTex BindTexture = glp("glBindTexture");
    PTexParam TexParameteri = glp("glTexParameteri"); PTexImg TexImage2D = glp("glTexImage2D");
    PFbTex FramebufferTexture2D = glp("glFramebufferTexture2D");
    g_icons = -1;
    if (!GenTextures || !BindTexture || !TexParameteri || !TexImage2D || !FramebufferTexture2D) return;
    BITMAPINFO bi = { { sizeof(BITMAPINFOHEADER), BADGE * 4, BADGE, 1, 32, BI_RGB } }; void *bits;
    HDC dc = CreateCompatibleDC(NULL); HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!bm) { DeleteDC(dc); return; }
    HGDIOBJ old = SelectObject(dc, bm);
    RECT all = { 0, 0, BADGE * 4, BADGE }; FillRect(dc, &all, (HBRUSH)GetStockObject(BLACK_BRUSH));
    static const COLORREF col[4] = { RGB(16, 124, 16), RGB(212, 20, 36), RGB(16, 92, 214), RGB(240, 176, 0) };
    static const char *let[4] = { "A", "B", "X", "Y" };
    HFONT f = CreateFontA(-44, 0, 0, 0, FW_BOLD, 0, 0, 0, ANSI_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, "Arial");
    HGDIOBJ of = SelectObject(dc, f); SetBkMode(dc, TRANSPARENT);
    for (int i = 0; i < 4; i++) {
        HBRUSH br = CreateSolidBrush(col[i]); HPEN pn = CreatePen(PS_SOLID, 3, RGB(230, 230, 230));
        HGDIOBJ ob = SelectObject(dc, br), op = SelectObject(dc, pn);
        Ellipse(dc, i * BADGE + 3, 3, i * BADGE + BADGE - 3, BADGE - 3);
        SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(br); DeleteObject(pn);
        RECT r = { i * BADGE, 0, i * BADGE + BADGE, BADGE }; SetTextColor(dc, RGB(255, 255, 255));
        DrawTextA(dc, let[i], 1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    GdiFlush();
    int otex; gl.GetIntegerv(GL_TEXTURE_BINDING_2D, &otex);
    int ofb; gl.GetIntegerv(GL_FRAMEBUFFER_BINDING, &ofb);
    GenTextures(1, &g_itex); BindTexture(GL_TEXTURE_2D, g_itex);
    TexParameteri(GL_TEXTURE_2D, 0x2801, GL_LINEAR); TexParameteri(GL_TEXTURE_2D, 0x2800, GL_LINEAR);
    TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, BADGE * 4, BADGE, 0, 0x80E1, 0x1401, bits);   // BGRA bytes, rows bottom-up (as GL)
    BindTexture(GL_TEXTURE_2D, otex);
    gl.GenFramebuffers(1, &g_ifbo); gl.BindFramebuffer(GL_FRAMEBUFFER, g_ifbo);
    FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_itex, 0);
    gl.BindFramebuffer(GL_FRAMEBUFFER, ofb);
    SelectObject(dc, of); DeleteObject(f); SelectObject(dc, old); DeleteObject(bm); DeleteDC(dc);
    g_icons = 1; dlog("badges ready");
}
// badge i at (x,y) in 640x480 front-end units, size s units, into the centred 4:3 area x0..x0+w43 of a W x H window
static void put_badge(int i, float x, float y, float s, int x0, int w43, int H) {
    float k = w43 / 640.0f;
    int dx0 = x0 + (int)(x * k), dx1 = x0 + (int)((x + s) * k), dy1 = H - (int)(y * H / 480.0f), dy0 = H - (int)((y + s) * H / 480.0f);
    gl.BlitFramebuffer(i * BADGE, 0, i * BADGE + BADGE, BADGE, dx0, dy0, dx1, dy1, GL_COLOR_BUFFER_BIT, GL_LINEAR);
}
static int g_noicons;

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
    if (!g_noicons && g_icons == 0) make_badges();
    if (!g_noicons && g_icons > 0 && g_bar) {
        gl.BindFramebuffer(GL_READ_FRAMEBUFFER, g_ifbo); gl.ReadBuffer(GL_COLOR_ATTACHMENT0);
        gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, dfb); gl.DrawBuffer(dbuf);
        put_badge(1, 5.0f, 459.0f, 17.0f, x0, w43, H);     // B: back
        put_badge(2, 312.0f, 459.0f, 17.0f, x0, w43, H);   // X: RACE
        put_badge(3, 441.0f, 459.0f, 17.0f, x0, w43, H);   // Y: options
    }
    // restore
    gl.BindFramebuffer(GL_READ_FRAMEBUFFER, rfb); gl.ReadBuffer(rbuf);
    gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, dfb); gl.DrawBuffer(dbuf);
    gl.ClearColor(cc[0], cc[1], cc[2], cc[3]); gl.ColorMask((unsigned char)cm[0], (unsigned char)cm[1], (unsigned char)cm[2], (unsigned char)cm[3]);
    if (sc) gl.Enable(GL_SCISSOR_TEST);
}

__declspec(dllexport) int __stdcall THRASH_pageflip(void) {
    g_cnt[IX_pageflip_0]++; g_frame++;
    if (g_frame % 30 == 1) { g_menu_off = exists("wsfix.off"); g_noicons = exists("wsfix.noicons"); }
    // front-end frames: the game clips to a 4:3 logical screen (640x480)
    int fe = g_clipw > 0 && g_clipw * 3 == g_cliph * 4;
    btn_frame_end(fe);
    if (g_dump) for (int i = 0; i < g_npub; i++) dlog("button %.0f,%.0f..%.0f,%.0f hover %d", g_pub[i].x0, g_pub[i].y0, g_pub[i].x1, g_pub[i].y1, g_pub[i].hover);
    if (!g_menu_off && fe) pillarbox();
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
