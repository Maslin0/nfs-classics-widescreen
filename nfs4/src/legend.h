// legend.h — console-style button legend ("(A) Select / (B) Back") for Thrash renderer proxies (NFS2-NFS4).
// The picture is drawn with GDI once, uploaded through the game's own renderer API (THRASH_talloc /
// THRASH_tupdate, 16-bit RGB565 texture, format 4) and drawn with THRASH_drawquad as a 2D quad, so it works
// with any Thrash driver (OpenGL, nGlide, Vulkan, ...). It goes into the black bar beside the 4:3 menus.
// The texture is created again after THRASH_treset (the game frees all textures there).
#pragma once
#include <windows.h>
// depth values of the drawn 2D quad: NFS2/NFS5 draw their 2D with z = 0, rhw = 1; NFS3 uses z ~ 1, rhw = 1/65536
// texture format: 4 = RGB565 (NFS2), 7 = ARGB4444 (NFS3; black becomes transparent)
#ifndef LEG_FMT
#define LEG_FMT 4
#endif
static unsigned short leg_pix(DWORD c) {
    unsigned r = (c >> 16) & 0xff, g = (c >> 8) & 0xff, b = c & 0xff;
#if LEG_FMT == 7
    unsigned m = r > g ? (r > b ? r : b) : (g > b ? g : b);
    unsigned a = m < 24 ? 0 : 15;
    return (unsigned short)(a << 12 | (r >> 4) << 8 | (g >> 4) << 4 | (b >> 4));
#else
    return (unsigned short)((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3));
#endif
}
#ifndef LEG_Z
#define LEG_Z 0.0f
#define LEG_RHW 1.0f
#endif

typedef struct { float x, y, z, rhw; DWORD color, spec; float u, v; } LEG_TV;
typedef int (__stdcall *LEG_talloc)(int, int, int, int, int);
typedef int (__stdcall *LEG_tupdate)(int, int, int);
typedef int (__stdcall *LEG_settex)(int);
typedef int (__stdcall *LEG_quad)(void *, void *, void *, void *);

#define LEG_W 256
#define LEG_H 128
static int g_leg_tex;                 // Thrash texture handle, 0 = not made yet
static unsigned short g_leg_px[LEG_W * LEG_H];
static int g_leg_ready;               // picture rendered into g_leg_px
#define LEG2_W 256
#define LEG2_H 32
// uploaded as a square 256x256 texture (some Thrash drivers only take square ones), picture in the top rows
#define LEG2_TH 256
static int g_leg2_tex; static unsigned short g_leg2_px[LEG2_W * LEG2_TH]; static int g_leg2_ready;
// one-row variant for menus without black bars: "(A) Select   (B) Back"
static void legend_render_row(void) {
    BITMAPINFO bi = { { sizeof(BITMAPINFOHEADER), LEG2_W, -LEG2_H, 1, 32, BI_RGB } }; DWORD *bits;
    HDC dc = CreateCompatibleDC(NULL); HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&bits, NULL, 0);
    if (!bm) { DeleteDC(dc); return; }
    HGDIOBJ old = SelectObject(dc, bm);
    RECT all = { 0, 0, LEG2_W, LEG2_H }; FillRect(dc, &all, (HBRUSH)GetStockObject(BLACK_BRUSH));
    static const COLORREF col[2] = { RGB(16, 124, 16), RGB(212, 20, 36) };
    static const char *let[2] = { "A", "B" }, *txt[2] = { "Select", "Back" };
    HFONT fb = CreateFontA(-20, 0, 0, 0, FW_BOLD, 0, 0, 0, ANSI_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, "Arial");
    HFONT ft = CreateFontA(-19, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, ANSI_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, "Arial");
    SetBkMode(dc, TRANSPARENT);
    for (int i = 0; i < 2; i++) {
        int x = 4 + i * 128;
        HBRUSH br = CreateSolidBrush(col[i]); HPEN pn = CreatePen(PS_SOLID, 2, RGB(230, 230, 230));
        HGDIOBJ ob = SelectObject(dc, br), op = SelectObject(dc, pn);
        Ellipse(dc, x, 3, x + 27, 30);
        SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(br); DeleteObject(pn);
        HGDIOBJ of = SelectObject(dc, fb); SetTextColor(dc, RGB(255, 255, 255));
        RECT r = { x, 3, x + 27, 30 }; DrawTextA(dc, let[i], 1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(dc, ft); SetTextColor(dc, RGB(235, 235, 235));
        RECT t = { x + 33, 0, x + 128, 32 }; DrawTextA(dc, txt[i], -1, &t, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SelectObject(dc, of);
    }
    GdiFlush();
    for (int i = 0; i < LEG2_W * LEG2_H; i++) {
        g_leg2_px[i] = leg_pix(bits[i]);
    }
    DeleteObject(fb); DeleteObject(ft); SelectObject(dc, old); DeleteObject(bm); DeleteDC(dc);
    g_leg2_ready = 1;
}
// draws the one-row legend into the rectangle x0,y0 - x1,y1 (frame coordinates)
static void legend_draw_row(float x0, float y0, float x1, float y1, LEG_talloc ta, LEG_tupdate tu, LEG_settex st, LEG_quad dq) {
    if (!ta || !tu || !st || !dq) return;
    if (!g_leg2_ready) legend_render_row();
    if (!g_leg2_ready) return;
    if (!g_leg2_tex) { g_leg2_tex = ta(LEG2_W, LEG2_TH, LEG_FMT, 0, 0); if (!g_leg2_tex) return; tu(g_leg2_tex, (int)g_leg2_px, 0); }
    LEG_TV v[4] = {
        { x0, y0, LEG_Z, LEG_RHW, 0xFFFFFFFF, 0, 0.0f, 0.0f }, { x1, y0, LEG_Z, LEG_RHW, 0xFFFFFFFF, 0, 1.0f, 0.0f },
        { x1, y1, LEG_Z, LEG_RHW, 0xFFFFFFFF, 0, 1.0f, (float)LEG2_H / LEG2_TH }, { x0, y1, LEG_Z, LEG_RHW, 0xFFFFFFFF, 0, 0.0f, (float)LEG2_H / LEG2_TH } };
    st(g_leg2_tex);
    dq(&v[0], &v[1], &v[2], &v[3]);
}

static void legend_render(void) {
    BITMAPINFO bi = { { sizeof(BITMAPINFOHEADER), LEG_W, -LEG_H, 1, 32, BI_RGB } }; DWORD *bits;
    HDC dc = CreateCompatibleDC(NULL); HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&bits, NULL, 0);
    if (!bm) { DeleteDC(dc); return; }
    HGDIOBJ old = SelectObject(dc, bm);
    RECT all = { 0, 0, LEG_W, LEG_H }; FillRect(dc, &all, (HBRUSH)GetStockObject(BLACK_BRUSH));
    static const COLORREF col[2] = { RGB(16, 124, 16), RGB(212, 20, 36) };
    static const char *let[2] = { "A", "B" }, *txt[2] = { "Select", "Back" };
    HFONT fb = CreateFontA(-38, 0, 0, 0, FW_BOLD, 0, 0, 0, ANSI_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, "Arial");
    HFONT ft = CreateFontA(-34, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, ANSI_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, "Arial");
    SetBkMode(dc, TRANSPARENT);
    for (int i = 0; i < 2; i++) {
        int y = i * 64;
        HBRUSH br = CreateSolidBrush(col[i]); HPEN pn = CreatePen(PS_SOLID, 3, RGB(230, 230, 230));
        HGDIOBJ ob = SelectObject(dc, br), op = SelectObject(dc, pn);
        Ellipse(dc, 6, y + 6, 58, y + 58);
        SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(br); DeleteObject(pn);
        HGDIOBJ of = SelectObject(dc, fb); SetTextColor(dc, RGB(255, 255, 255));
        RECT r = { 6, y + 6, 58, y + 58 }; DrawTextA(dc, let[i], 1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(dc, ft); SetTextColor(dc, RGB(235, 235, 235));
        RECT t = { 72, y, LEG_W, y + 64 }; DrawTextA(dc, txt[i], -1, &t, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SelectObject(dc, of);
    }
    GdiFlush();
    for (int i = 0; i < LEG_W * LEG_H; i++) {
        g_leg_px[i] = leg_pix(bits[i]);
    }
    DeleteObject(fb); DeleteObject(ft); SelectObject(dc, old); DeleteObject(bm); DeleteDC(dc);
    g_leg_ready = 1;
}
static void legend_reset(void) { g_leg_tex = 0; g_leg2_tex = 0; }
// W x H: the 2D coordinate space of the frame (screen pixels); bar = width of the black bar on each side
static void legend_draw(int W, int H, int bar, LEG_talloc ta, LEG_tupdate tu, LEG_settex st, LEG_quad dq) {
    if (bar < 90 || !ta || !tu || !st || !dq) return;
    if (!g_leg_ready) legend_render();
    if (!g_leg_ready) return;
    if (!g_leg_tex) { g_leg_tex = ta(LEG_W, LEG_H, LEG_FMT, 0, 0); if (!g_leg_tex) return; tu(g_leg_tex, (int)g_leg_px, 0); }
    float lw = (float)(bar - bar / 8); if (lw > H * 0.22f) lw = H * 0.22f;
    float lh = lw * LEG_H / LEG_W, x0 = W - bar + (bar - lw) * 0.5f, y0 = H - lh - H * 0.04f;
    LEG_TV v[4] = {
        { x0, y0, LEG_Z, LEG_RHW, 0xFFFFFFFF, 0, 0.0f, 0.0f }, { x0 + lw, y0, LEG_Z, LEG_RHW, 0xFFFFFFFF, 0, 1.0f, 0.0f },
        { x0 + lw, y0 + lh, LEG_Z, LEG_RHW, 0xFFFFFFFF, 0, 1.0f, 1.0f }, { x0, y0 + lh, LEG_Z, LEG_RHW, 0xFFFFFFFF, 0, 0.0f, 1.0f } };
    st(g_leg_tex);
    dq(&v[0], &v[1], &v[2], &v[3]);
}
