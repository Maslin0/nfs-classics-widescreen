// nfs1fix: replacement IFORCE.DLL for The Need for Speed SE (Windows, NFS_WIN.EXE 1996-06-19).
// The game imports IFORCE.DLL (I-Force joystick), so this DLL is loaded before the game starts; DllMain
// applies in-memory patches: Windows 10 compatibility, no-CD, widescreen (Hor+) and XInput gamepads.
#include <windows.h>
#include <stdio.h>
#include <mmsystem.h>

static FILE *g_log;
static int g_debug;
void dlog(const char *fmt, ...) {
    va_list ap; if (!g_log) return;
    va_start(ap, fmt); vfprintf(g_log, fmt, ap); va_end(ap); fputc('\n', g_log); fflush(g_log);
}

static void patch(DWORD va, const void *bytes, SIZE_T n) {
    DWORD old; VirtualProtect((void *)va, n, PAGE_EXECUTE_READWRITE, &old);
    memcpy((void *)va, bytes, n);
    VirtualProtect((void *)va, n, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void *)va, n);
}
static void patch32(DWORD va, DWORD v) { patch(va, &v, 4); }
static void patch_jmp(DWORD va, void *target) {
    BYTE j[5] = { 0xE9 }; *(DWORD *)(j + 1) = (DWORD)target - (va + 5); patch(va, j, 5);
}
static void patch_call(DWORD va, void *target) {
    BYTE j[5] = { 0xE8 }; *(DWORD *)(j + 1) = (DWORD)target - (va + 5); patch(va, j, 5);
}

// Replace every IAT entry of the exe that imports `func` from `dll` (case-insensitive DLL name).
static int hook_iat(const char *dll, const char *func, void *repl, void **orig) {
    BYTE *base = (BYTE *)GetModuleHandleA(NULL); int n = 0;
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)(base +
        nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
    for (; d->Name; d++) {
        if (_stricmp((char *)base + d->Name, dll)) continue;
        IMAGE_THUNK_DATA *names = (IMAGE_THUNK_DATA *)(base + (d->OriginalFirstThunk ? d->OriginalFirstThunk : d->FirstThunk));
        IMAGE_THUNK_DATA *iat = (IMAGE_THUNK_DATA *)(base + d->FirstThunk);
        for (; names->u1.AddressOfData; names++, iat++) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
            IMAGE_IMPORT_BY_NAME *ibn = (IMAGE_IMPORT_BY_NAME *)(base + names->u1.AddressOfData);
            if (strcmp((char *)ibn->Name, func)) continue;
            if (orig && !*orig) *orig = (void *)iat->u1.Function;
            patch32((DWORD)&iat->u1.Function, (DWORD)repl); n++;
        }
    }
    dlog("hook %s!%s: %d slot(s)", dll, func, n);
    return n;
}

static void log_stack(const char *tag, DWORD *sp) {
    char line[600]; int o = 0;
    for (int i = 0; i < 400 && o < 560 && !IsBadReadPtr(sp + i, 4); i++) if (sp[i] >= 0x401000 && sp[i] < 0x4ad000) o += sprintf(line + o, " %08lx", sp[i]);
    dlog("%s stack:%s", tag, line);
}

// ======================= OS compatibility =======================
// 1996 code overflows on >2GB memory / disk values.
static void WINAPI My_GlobalMemoryStatus(LPMEMORYSTATUS m) {
    MEMORYSTATUSEX x = { sizeof(x) }; GlobalMemoryStatusEx(&x);
    m->dwLength = sizeof(*m); m->dwMemoryLoad = x.dwMemoryLoad;
    m->dwTotalPhys = m->dwAvailPhys = 256u << 20;
    m->dwTotalPageFile = m->dwAvailPageFile = 512u << 20;
    m->dwTotalVirtual = m->dwAvailVirtual = 1024u << 20;
}
static BOOL WINAPI My_GetDiskFreeSpaceA(LPCSTR root, LPDWORD spc, LPDWORD bps, LPDWORD freec, LPDWORD totc) {
    BOOL r = GetDiskFreeSpaceA(root, spc, bps, freec, totc);
    if (r && spc && bps) {   // clamp to ~1 GB
        DWORD clus = (*spc) * (*bps), maxc = clus ? (1u << 30) / clus : 0;
        if (freec && *freec > maxc) *freec = maxc;
        if (totc && *totc > maxc) *totc = maxc;
    }
    return r;
}
// No-CD: report the drive the game lives on as a CD-ROM (all CD data is copied to the game folder).
static char g_gamedrive;
static UINT WINAPI My_GetDriveTypeA(LPCSTR root) {
    if (root && (root[0] | 0x20) == (g_gamedrive | 0x20) && root[1] == ':') return DRIVE_CDROM;
    return GetDriveTypeA(root);
}
// The game toggles Caps/Num/Scroll Lock with keybd_event at race start; that injects keys system-wide. Ignore.
static void WINAPI My_keybd_event(BYTE vk, BYTE sc, DWORD fl, ULONG_PTR x) {}

// initgraphics: main thread starts the window thread, then Sleep(1) and expects the window to exist.
static void __cdecl wait_window_thread(int ms_unused) {
    volatile HWND *hwnd = (volatile HWND *)0x52d2f8;
    DWORD t0 = GetTickCount();
    while (!*hwnd && GetTickCount() - t0 < 5000) Sleep(1);
    Sleep(50);
    dlog("window thread wait: hwnd=%p after %lu ms", *hwnd, GetTickCount() - t0);
}

// game's internal debug printf (cdecl) -> our log (debug mode only)
static void __cdecl game_dbgprintf(const char *fmt, ...) {
    char buf[1024]; va_list ap; va_start(ap, fmt); _vsnprintf(buf, sizeof(buf) - 1, fmt, ap); va_end(ap);
    buf[sizeof(buf) - 1] = 0; size_t n = strlen(buf); while (n && (buf[n-1] == '\n' || buf[n-1] == '\r')) buf[--n] = 0;
    dlog("[game %5lu] %s", GetCurrentThreadId(), buf);
}

// ======================= DirectDraw layer =======================
// Widescreen: the game asks for 640x480x8; we set g_wideW x 480 instead and give the game a 640-wide window
// into the centre of the real surfaces (Lock pointer +g_ox, width 640, Blt rects shifted). All 2D (menus,
// HUD, dashboard) is therefore drawn unstretched in the middle; the side columns are filled at Flip time
// from the widened 3D view of the current frame, or black.
static int g_wideW = 856;          // physical mode width (480 * aspect, multiple of 8)
static int g_ox;                   // (g_wideW - 640) / 2
static int g_trace;
static volatile DWORD g_lastframe;
static volatile LONG g_nflip, g_nlock, g_nblt, g_nfast, g_nframe;
typedef HRESULT (WINAPI *Flip_t)(void *self, void *tgt, DWORD fl);
typedef HRESULT (WINAPI *Lock_t)(void *self, RECT *r, DWORD *desc, DWORD fl, HANDLE ev);
typedef HRESULT (WINAPI *Unlock_t)(void *self, void *p);
typedef HRESULT (WINAPI *Blt_t)(void *self, RECT *dr, void *src, RECT *sr, DWORD fl, void *fx);
typedef HRESULT (WINAPI *BltFast_t)(void *self, DWORD x, DWORD y, void *src, RECT *sr, DWORD tr);
typedef HRESULT (WINAPI *GSD_t)(void *self, DWORD *desc);
typedef HRESULT (WINAPI *GAS_t)(void *self, DWORD *caps, void **out);
typedef HRESULT (WINAPI *SDM_t)(void *self, DWORD w, DWORD h, DWORD bpp);
typedef HRESULT (WINAPI *GDM_t)(void *self, DWORD *desc);
typedef HRESULT (WINAPI *CS_t)(void *self, DWORD *desc, void **surf, void *outer);
typedef HRESULT (WINAPI *DDC_t)(GUID *, void **, void *);
static Flip_t Real_Flip; static Lock_t Real_Lock; static Unlock_t Real_Unlock; static Blt_t Real_Blt;
static BltFast_t Real_BltFast; static GSD_t Real_GetSurfaceDesc; static GAS_t Real_GetAttachedSurface;
static SDM_t Real_SetDisplayMode; static GDM_t Real_GetDisplayMode; static CS_t Real_CreateSurface;
static DDC_t Real_DirectDrawCreate;

static int is_screen(void *surf) {           // real size == wide mode -> primary or back buffer
    if (!g_ox || !surf) return 0;
    DWORD d[0x6c / 4] = { 0x6c };
    if (Real_GetSurfaceDesc(surf, d) != 0) return 0;
    return d[3] == (DWORD)g_wideW && d[2] == 480;
}
static void shift_rect(RECT *dst, const RECT *r) { *dst = *r; dst->left += g_ox; dst->right += g_ox; }

// wide 3D image of the current frame (set by the race renderer hooks), consumed at Flip
static BYTE *g_side_src; static int g_side_y0, g_side_y1, g_side_pitch; static DWORD g_view;

static void *g_last_screen, *g_primary;          // last screen surface the game locked (race draws to the visible page)

// ---- console-style button legend in the right black column of menus: "(A) Select" / "(B) Back" ----
// Drawn once with GDI and reduced to 5 colours; each frame they are mapped to the nearest entries of the
// surface's current palette (menu palettes change). Off with the file nfs1fix.nolegend.
#define LG_W 100
#define LG_H 50
static BYTE g_lg[LG_W * LG_H];          // 0 = background (keep), 1 white, 2 green, 3 red, 4 light grey
static int g_lg_ready, g_nolegend;
static void legend_make(void) {
    BITMAPINFO bi = { { sizeof(BITMAPINFOHEADER), LG_W, -LG_H, 1, 32, BI_RGB } }; DWORD *bits;
    HDC dc = CreateCompatibleDC(NULL); HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&bits, NULL, 0);
    if (!bm) { DeleteDC(dc); return; }
    HGDIOBJ old = SelectObject(dc, bm);
    RECT all = { 0, 0, LG_W, LG_H }; FillRect(dc, &all, (HBRUSH)GetStockObject(BLACK_BRUSH));
    HFONT fb = CreateFontA(-15, 0, 0, 0, FW_BOLD, 0, 0, 0, ANSI_CHARSET, 0, 0, NONANTIALIASED_QUALITY, 0, "Arial");
    HFONT ft = CreateFontA(-14, 0, 0, 0, FW_BOLD, 0, 0, 0, ANSI_CHARSET, 0, 0, NONANTIALIASED_QUALITY, 0, "Arial");
    static const COLORREF col[2] = { RGB(0, 255, 0), RGB(255, 0, 0) };
    static const char *let[2] = { "A", "B" }, *txt[2] = { "Select", "Back" };
    SetBkMode(dc, TRANSPARENT);
    for (int i = 0; i < 2; i++) {
        int y = 3 + i * 24;
        HBRUSH br = CreateSolidBrush(col[i]); HGDIOBJ ob = SelectObject(dc, br), op = SelectObject(dc, GetStockObject(NULL_PEN));
        Ellipse(dc, 2, y, 22, y + 20);
        SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(br);
        HGDIOBJ of = SelectObject(dc, fb); SetTextColor(dc, RGB(255, 255, 255));
        RECT r = { 2, y, 22, y + 20 }; DrawTextA(dc, let[i], 1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(dc, ft); SetTextColor(dc, RGB(200, 200, 200));
        RECT t = { 28, y, LG_W, y + 20 }; DrawTextA(dc, txt[i], -1, &t, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SelectObject(dc, of);
    }
    GdiFlush();
    for (int i = 0; i < LG_W * LG_H; i++) {
        DWORD c = bits[i]; int r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255;
        g_lg[i] = (r < 40 && g < 40 && b < 40) ? 0 : (r > 230 && g > 230 && b > 230) ? 1 : (g > 200 && r < 80) ? 2 : (r > 200 && g < 80) ? 3 : 4;
    }
    DeleteObject(fb); DeleteObject(ft); SelectObject(dc, old); DeleteObject(bm); DeleteDC(dc);
    g_lg_ready = 1;
}
static void legend_put(void *surf, BYTE *p, int pitch, int x0, int y0) {   // surf: the surface that holds the palette (primary)
    if (!g_lg_ready) legend_make();
    if (!g_lg_ready) return;
    PALETTEENTRY pe[256]; void *pal = 0; void **vt = *(void ***)surf;
    if (((HRESULT (WINAPI *)(void *, void **))vt[20])(surf, &pal) != 0 || !pal) { static int n; if (!n++) dlog("legend: no palette on %p", surf); return; }
    { static int n; if (!n++) dlog("legend: drawing at %d,%d", x0, y0); }
    void **pvt = *(void ***)pal;
    ((HRESULT (WINAPI *)(void *, DWORD, DWORD, DWORD, PALETTEENTRY *))pvt[4])(pal, 0, 0, 256, pe);
    ((ULONG (WINAPI *)(void *))pvt[2])(pal);
    static const int want[5][3] = { { 0, 0, 0 }, { 255, 255, 255 }, { 20, 190, 20 }, { 220, 20, 30 }, { 190, 190, 190 } };
    BYTE map[5];
    for (int k = 0; k < 5; k++) {
        int best = 0, bd = 1 << 30;
        for (int i = 0; i < 256; i++) {
            int dr = pe[i].peRed - want[k][0], dg = pe[i].peGreen - want[k][1], db = pe[i].peBlue - want[k][2], d = dr * dr + dg * dg + db * db;
            if (d < bd) { bd = d; best = i; }
        }
        map[k] = (BYTE)best;
    }
    for (int y = 0; y < LG_H; y++)
        for (int x = 0; x < LG_W; x++) { BYTE c = g_lg[y * LG_W + x]; if (c) p[(y0 + y) * pitch + x0 + x] = map[c]; }
}

static void fill_sides_surface(void *surf) {
    DWORD d[0x6c / 4] = { 0x6c };
    if (Real_Lock(surf, NULL, d, 1, 0) != 0) return;
    BYTE *p = (BYTE *)d[9]; int pitch = d[4], w = d[3], h = d[2];
    if (w == g_wideW) {
        int rw = w - g_ox - 640;
        for (int y = 0; y < h; y++) {
            BYTE *row = p + y * pitch;
            if (g_side_src && y >= g_side_y0 && y < g_side_y1) {
                BYTE *s = g_side_src + y * g_side_pitch;
                memcpy(row, s, g_ox); memcpy(row + g_ox + 640, s + g_ox + 640, rw);
            } else {
                memset(row, 0, g_ox); memset(row + g_ox + 640, 0, rw);
            }
        }
        // menus (no race frame for 300 ms): button legend at the bottom of the right column
        if (!g_side_src && !g_nolegend && rw >= LG_W && GetTickCount() - g_lastframe >= 300)
            legend_put(g_primary ? g_primary : surf, p, pitch, g_ox + 640 + (rw - LG_W) / 2, h - LG_H - 10);
    }
    Real_Unlock(surf, NULL);
}
// Race screen composition. During a race frame the game draws to the visible page incrementally (the HUD bar
// and the gauges are drawn once, later only changed digits / the needle), so its screen is redirected to a
// persistent 640x480 shadow (g_shadow); after each frame the real 16:9 page is built from it:
//  * centre = shadow; sides = wide 3D image
//  * top info bar (rows 0..33): left group (times) at the left edge, right group (speed, gear, distance, lap)
//    at the right edge, the empty middle widened. Unscaled.
//  * cockpit view: the dashboard below the 3D window continues to the edges in its dominant edge colour.
//  * outside views: tachometer (left) and map (right) move to the screen edges, the bottom strip continues.
#define BAR_H 34
#define BAR_SPLIT 258
#define HUD_Y0 240
#define HUD_W 200
static BYTE *g_shadow;            // the game's view of the 640x480 screen during race frames
static int g_in_frame, g_shadow_locks;
static DWORD g_wide3d, g_crop3d;
static int g_wide_active;
static BYTE *win_pixels(DWORD win);
static void race_compose(void *surf) {
    DWORD d[0x6c / 4] = { 0x6c };
    if (!g_shadow || Real_Lock(surf, NULL, d, 1, 0) != 0) return;
    BYTE *p = (BYTE *)d[9], *sh = g_shadow; int pitch = d[4], w = d[3], h = d[2];
    if (w != g_wideW || h != 480) { Real_Unlock(surf, NULL); return; }
    int rw = w - g_ox - 640;
    for (int y = 0; y < 480; y++) {                       // centre + sides
        BYTE *row = p + y * pitch;
        memcpy(row + g_ox, sh + y * 640, 640);
        if (g_side_src && y >= g_side_y0 && y < g_side_y1) {
            BYTE *s = g_side_src + y * g_side_pitch;
            memcpy(row, s, g_ox); memcpy(row + g_ox + 640, s + g_ox + 640, rw);
        } else { memset(row, 0, g_ox); memset(row + g_ox + 640, 0, rw); }
    }
    if (*(int *)0x513e70 >= 300) {   // top bar; during the start countdown (race clock < 300) the lights stay 4:3
        for (int y = 0; y < BAR_H; y++) {
            BYTE *row = p + y * pitch, *s = sh + y * 640;
            memcpy(row, s, BAR_SPLIT);
            memset(row + BAR_SPLIT, s[BAR_SPLIT], 2 * g_ox);
            memcpy(row + BAR_SPLIT + 2 * g_ox, s + BAR_SPLIT, 640 - BAR_SPLIT);
        }
    }
    if (g_side_src && g_side_y1 > BAR_H && g_side_y1 < h) {
        if (g_view == 0x4b7328) {
            // cockpit: the 640 cockpit picture is cut into three unscaled pieces - left pillar [0,CK_L),
            // centre (vent, wheel, gauges) [CK_L,CK_R), right dash with map and mirror [CK_R,640) - placed
            // at the left edge / centre / right edge. The two gaps get the plain dashboard band next to the cut
            // (spread across the gap) where the cockpit is opaque and the wide 3D image where it is see-through.
            #define CK_L 78
            #define CK_R 500
            #define CK_BAND 16
            for (int y = BAR_H; y < h; y++) {
                BYTE *row = p + y * pitch, *s = sh + y * 640;
                BYTE *w3 = y < g_side_y1 ? g_side_src + y * g_side_pitch : NULL;
                #define OV(x) (!w3 || s[x] != w3[g_ox + (x)])
                if (w3) memcpy(row, w3, w);                     // 3D everywhere first
                for (int x = 0; x < 640; x++) {
                    if (!OV(x)) continue;
                    int X = x < CK_L ? x : x < CK_R ? x + g_ox : x + 2 * g_ox;
                    row[X] = s[x];
                }
                for (int k = 0; k < g_ox; k++) {
                    int t = k * CK_BAND / g_ox;                     // the band next to the cut, spread over the gap
                    int xl = CK_L - CK_BAND + t, xr = CK_R + t;      // right: plain dash between the cut and the map
                    if (OV(xl)) row[CK_L + k] = s[xl];
                    if (OV(xr)) row[CK_R + g_ox + k] = s[xr];
                }
                #undef OV
            }
        } else {
            // outside views. HUD pixels = shadow pixels that differ from the clean wide 3D image.
            for (int y = g_side_y1; y < h; y++) {          // bottom strip: continue its texture
                BYTE *row = p + y * pitch, *s = sh + y * 640;
                for (int x = 0; x < g_ox; x++) row[x] = s[256 + x % 128];
                for (int x = g_ox + 640; x < w; x++) row[x] = s[256 + x % 128];
            }
            for (int side = 0; side < 2; side++) {
                int sx = side ? 640 - HUD_W : 0;            // source x in the shadow
                int dx = side ? w - HUD_W : 0;              // destination x on the page
                for (int y = HUD_Y0; y < h; y++) {          // restore the background under the old position
                    BYTE *row = p + y * pitch, *s = sh + y * 640;
                    for (int x = 0; x < HUD_W; x++)
                        row[g_ox + sx + x] = y < g_side_y1 ? g_side_src[y * g_side_pitch + g_ox + sx + x] : s[256 + (sx + x) % 128];
                }
                for (int y = HUD_Y0; y < h; y++) {          // draw it at the edge
                    BYTE *row = p + y * pitch, *s = sh + y * 640;
                    for (int x = 0; x < HUD_W; x++) {
                        BYTE c = s[sx + x];
                        if (y >= g_side_y1 || c != g_side_src[y * g_side_pitch + g_ox + sx + x]) row[dx + x] = c;
                    }
                }
            }
        }
    }
    Real_Unlock(surf, NULL);
}
static void fill_sides(void *front) {      // before Flip: fill the back buffer
    if (!g_ox) return;
    void *back = NULL; DWORD caps[1] = { 4 /*DDSCAPS_BACKBUFFER*/ };
    if (Real_GetAttachedSurface(front, caps, &back) != 0 || !back) return;
    fill_sides_surface(back);
    ((ULONG (WINAPI *)(void *))(*(void ***)back)[2])(back);   // Release (GetAttachedSurface AddRef'd)
    g_side_src = NULL;
}

// Debug: dump the visible 8-bit frame (full wide surface) to shot.bmp when shot.req exists.
static void dump_frame(void *surf) {
    if (!g_debug || GetFileAttributesA("shot.req") == INVALID_FILE_ATTRIBUTES) return;
    DeleteFileA("shot.req");
    DWORD desc[0x6c / 4] = { 0x6c };
    if (Real_Lock(surf, NULL, desc, 1 /*WAIT*/, 0) != 0) { dlog("shot: lock failed"); return; }
    int w = desc[3], h = desc[2], pitch = desc[4]; BYTE *bits = (BYTE *)desc[9];
    PALETTEENTRY pe[256] = { 0 }; void *pal = 0;
    void **vt = *(void ***)surf;
    if (((HRESULT (WINAPI *)(void *, void **))vt[20])(surf, &pal) == 0 && pal) {
        void **pvt = *(void ***)pal;
        ((HRESULT (WINAPI *)(void *, DWORD, DWORD, DWORD, PALETTEENTRY *))pvt[4])(pal, 0, 0, 256, pe);
        ((ULONG (WINAPI *)(void *))pvt[2])(pal);
    }
    FILE *f = fopen("shot.bmp", "wb");
    if (f) {
        int rs = (w + 3) & ~3; BITMAPFILEHEADER fh = { 0x4d42 }; BITMAPINFOHEADER ih = { sizeof(ih), w, h, 1, 8 };
        fh.bfOffBits = sizeof(fh) + sizeof(ih) + 1024; fh.bfSize = fh.bfOffBits + rs * h;
        fwrite(&fh, sizeof(fh), 1, f); fwrite(&ih, sizeof(ih), 1, f);
        for (int i = 0; i < 256; i++) { BYTE q[4] = { pe[i].peBlue, pe[i].peGreen, pe[i].peRed, 0 }; fwrite(q, 4, 1, f); }
        BYTE pad[4] = { 0 };
        for (int y = h - 1; y >= 0; y--) { fwrite(bits + y * pitch, 1, w, f); fwrite(pad, 1, rs - w, f); }
        fclose(f);
    }
    Real_Unlock(surf, NULL);
    dlog("shot: %dx%d pitch %d", w, h, pitch);
}

static HRESULT WINAPI My_Lock(void *self, RECT *r, DWORD *desc, DWORD fl, HANDLE ev) {
    g_nlock++;
    if (!is_screen(self)) return Real_Lock(self, r, desc, fl, ev);
    g_last_screen = self;
    if (g_in_frame && g_shadow) {           // race frame: the game draws into the shadow screen
        HRESULT h = Real_GetSurfaceDesc(self, desc);
        if (h != 0) return h;
        desc[1] |= 0x8 | 0x800;             // DDSD_PITCH | DDSD_LPSURFACE
        desc[3] = 640; desc[4] = 640;
        desc[9] = (DWORD)(g_shadow + (r ? r->top * 640 + r->left : 0));
        g_shadow_locks++;
        return 0;
    }
    RECT rr; HRESULT h;
    if (r) { shift_rect(&rr, r); h = Real_Lock(self, &rr, desc, fl, ev); }
    else { h = Real_Lock(self, NULL, desc, fl, ev); if (h == 0) desc[9] += g_ox; }
    if (h == 0) desc[3] = 640;
    return h;
}
static HRESULT WINAPI My_Unlock(void *self, void *p) {
    if (g_shadow_locks > 0 && is_screen(self)) { g_shadow_locks--; return 0; }
    if (p && is_screen(self)) p = (BYTE *)p - g_ox;
    return Real_Unlock(self, p);
}
static HRESULT WINAPI My_GetSurfaceDesc(void *self, DWORD *d) {
    HRESULT h = Real_GetSurfaceDesc(self, d);
    if (h == 0 && g_ox && d[3] == (DWORD)g_wideW && d[2] == 480) d[3] = 640;
    return h;
}
static HRESULT WINAPI My_Blt(void *self, RECT *dr, void *src, RECT *sr, DWORD fl, void *fx) {
    RECT a, b;
    g_nblt++;
    if (dr && is_screen(self)) { shift_rect(&a, dr); dr = &a; }
    if (sr && src && is_screen(src)) { shift_rect(&b, sr); sr = &b; }
    return Real_Blt(self, dr, src, sr, fl, fx);
}
static HRESULT WINAPI My_BltFast(void *self, DWORD x, DWORD y, void *src, RECT *sr, DWORD tr) {
    RECT b;
    g_nfast++;
    if (is_screen(self)) x += g_ox;
    if (sr && src && is_screen(src)) { shift_rect(&b, sr); sr = &b; }
    return Real_BltFast(self, x, y, src, sr, tr);
}
static HRESULT WINAPI My_Flip(void *self, void *tgt, DWORD fl) {
    g_nflip++;
    fill_sides(self);
    HRESULT r = Real_Flip(self, tgt, fl);
    dump_frame(self);
    return r;
}
static HRESULT WINAPI My_SetDisplayMode(void *self, DWORD w, DWORD h, DWORD bpp) {
    if (g_ox && w == 640 && h == 480) w = g_wideW;
    HRESULT r = Real_SetDisplayMode(self, w, h, bpp);
    dlog("SetDisplayMode %lux%lux%lu -> %08lx", w, h, bpp, r);
    return r;
}
static HRESULT WINAPI My_GetDisplayMode(void *self, DWORD *d) {
    HRESULT h = Real_GetDisplayMode(self, d);
    if (h == 0 && g_ox && d[3] == (DWORD)g_wideW && d[2] == 480) d[3] = 640;
    return h;
}

static void hook_surface_vtbl(void *surf) {
    void **vt = *(void ***)surf;
    if (vt[11] == (void *)My_Flip) return;
    Real_Blt = (Blt_t)vt[5];                 patch32((DWORD)&vt[5], (DWORD)My_Blt);
    Real_BltFast = (BltFast_t)vt[7];         patch32((DWORD)&vt[7], (DWORD)My_BltFast);
    Real_Flip = (Flip_t)vt[11];              patch32((DWORD)&vt[11], (DWORD)My_Flip);
    Real_GetAttachedSurface = (GAS_t)vt[12];
    Real_GetSurfaceDesc = (GSD_t)vt[22];     patch32((DWORD)&vt[22], (DWORD)My_GetSurfaceDesc);
    Real_Lock = (Lock_t)vt[25];              patch32((DWORD)&vt[25], (DWORD)My_Lock);
    Real_Unlock = (Unlock_t)vt[32];          patch32((DWORD)&vt[32], (DWORD)My_Unlock);
}
static HRESULT WINAPI My_CreateSurface(void *self, DWORD *d, void **surf, void *outer) {
    // 1996 code omits DDSD_CAPS and sets DDSCAPS_TEXTURE on the primary chain; modern DirectDraw rejects that.
    if (d[0x68 / 4]) d[1] |= 1;                         // DDSD_CAPS
    if (d[0x68 / 4] & 0x200) d[0x68 / 4] &= ~0x1000u;   // primary: drop DDSCAPS_TEXTURE
    HRESULT r = Real_CreateSurface(self, d, surf, outer);
    if (r == 0 && surf && *surf) { hook_surface_vtbl(*surf); if (d[0x68 / 4] & 0x200) g_primary = *surf; }
    dlog("CreateSurface flags=%08lx %lux%lu backbuf=%lu caps=%08lx -> %08lx", d[1], d[3], d[2], d[5], d[0x68 / 4], r);
    return r;
}
static HRESULT WINAPI My_DirectDrawCreate(GUID *g, void **dd, void *outer) {
    HRESULT r = Real_DirectDrawCreate(g, dd, outer);
    if (r == 0 && dd && *dd) {
        void **vt = *(void ***)*dd;
        if (vt[6] != (void *)My_CreateSurface) {
            Real_CreateSurface = (CS_t)vt[6];      patch32((DWORD)&vt[6], (DWORD)My_CreateSurface);
            Real_GetDisplayMode = (GDM_t)vt[12];   patch32((DWORD)&vt[12], (DWORD)My_GetDisplayMode);
            Real_SetDisplayMode = (SDM_t)vt[21];   patch32((DWORD)&vt[21], (DWORD)My_SetDisplayMode);
        }
    }
    dlog("DirectDrawCreate(%p) -> %08lx", g, r);
    return r;
}

// ======================= widescreen 3D (Hor+) =======================
// The race renderer draws the 3D world into an off-screen buffer (window DAT_004c2d90, created at race start
// with the screen size), then the HUD / cockpit code copies it to the screen through masks built for 640.
// We create that buffer g_wideW wide and widen the camera viewports (same focal length, centre moved to the
// middle) so the world is rendered with a wider horizontal FOV. After the 3D pass the centre 640 columns are
// copied into a normal 640-wide buffer that the original HUD/cockpit code uses, and the full wide image is
// handed to fill_sides() for the screen columns outside the 640 window.
#define G_WIN3D   (*(DWORD *)0x4c2d90)
#define G_SCRW    (*(long *)0x51201c)
#define G_CLIPR   (*(long *)0x512024)
typedef DWORD (__cdecl *mkwin_t)(int w, int h, int flags);
static const mkwin_t game_mkwin = (mkwin_t)0x4730fc;
static DWORD g_wide3d, g_crop3d;     // window structs (wide render target, 640 copy for the HUD code)
static int g_wide_active, g_noinset;

static BYTE *win_pixels(DWORD win) { return (BYTE *)(*(DWORD *)(win + 0x2c) + 0x10); }

static DWORD __cdecl my_create3d(int w, int h, int flags) {     // replaces call at 0x44cada
    g_wide3d = g_crop3d = 0; g_wide_active = 0;
    if (!g_ox || w != 640 || h != 480) return game_mkwin(w, h, flags);
    g_wide3d = game_mkwin(g_wideW, h, flags);
    g_crop3d = game_mkwin(640, h, flags);
    g_wide_active = g_wide3d && g_crop3d;
    dlog("3D buffers: wide %08lx crop %08lx", g_wide3d, g_crop3d);
    return g_wide_active ? g_wide3d : g_wide3d ? g_wide3d : game_mkwin(w, h, flags);
}
static void dump_frame(void *surf);
static int pad_poll(void);
static int g_padset;
static DWORD g_prevframe;
static void __cdecl frame_pre(void) {
    g_nframe++; g_lastframe = GetTickCount();
    if (!g_padset && pad_poll()) {   // pad connected: switch the local player's steering + throttle to joystick (once)
        int idx = *(int *)0x4fbb08;
        if (idx >= 0 && idx < 8) { *(int *)(0x4fb724 + idx * 12) = 1; *(int *)(0x4fb728 + idx * 12) = 1; *(int *)(0x4fb72c + idx * 12) = 0; }
        g_padset = 1;
        dlog("gamepad: player %d controls set to joystick", idx);
    }
    if (g_ox && g_last_screen) {
        if (!g_shadow) g_shadow = (BYTE *)calloc(640, 480);
        if (g_shadow && GetTickCount() - g_prevframe > 300) {   // race (re)started: take over the current screen
            DWORD d[0x6c / 4] = { 0x6c };
            if (Real_Lock(g_last_screen, NULL, d, 1, 0) == 0) {
                for (int y = 0; y < 480; y++) memcpy(g_shadow + y * 640, (BYTE *)d[9] + y * d[4] + g_ox, 640);
                Real_Unlock(g_last_screen, NULL);
            }
        }
        g_in_frame = 1; g_shadow_locks = 0;
    }
    g_prevframe = GetTickCount();
    if (!g_wide_active) return;
    G_WIN3D = g_wide3d;
    G_CLIPR = g_wideW;
}
static void __cdecl frame_post(void) {
    int was = g_in_frame; g_in_frame = 0;
    if (was && g_last_screen) race_compose(g_last_screen);   // the race draws straight to the visible page
    if (!g_wide_active) return;
    G_WIN3D = g_wide3d;
    g_side_src = NULL;
    if (g_last_screen) dump_frame(g_last_screen);
}
// 3D pass done (before the HUD / cockpit code): copy the centre to the 640 buffer, expose the wide image.
typedef void (*voidfn_t)(void);
static void __cdecl after_3d(void) {
    if (!g_wide_active || G_WIN3D != g_wide3d) return;
    BYTE *src = win_pixels(g_wide3d), *dst = win_pixels(g_crop3d);
    for (int y = 0; y < 480; y++) memcpy(dst + y * 640, src + y * g_wideW + g_ox, 640);
    DWORD cam = *(DWORD *)0x511fe8, v = cam ? *(DWORD *)(cam + 0x1c) : 0;
    g_side_src = src; g_side_pitch = g_wideW;
    g_view = v;
    g_side_y0 = v ? *(long *)(v + 0x1c) : 0; g_side_y1 = v ? g_side_y0 + *(long *)(v + 0x24) : 480;
    if (g_side_y0 < 34) g_side_y0 = 34;     // keep the HUD bar rows black across the full width
    G_WIN3D = g_crop3d;
}
static DWORD g_frame_fn = 0x44cc64;
static __declspec(naked) void hook_frame(void) {   // replaces call 0x44cc64 at 0x44d28a (Watcom regs preserved)
    __asm {
        pushad
        call frame_pre
        popad
        call dword ptr [g_frame_fn]
        pushad
        call frame_post
        popad
        ret
    }
}
// The static HUD bar (0x4218d0) is drawn once into the 3D buffer at 640 coordinates: draw it into the 640
// buffer instead and copy that into the wide buffer at +g_ox.
typedef void (__cdecl *selwin_t)(DWORD win);
static const selwin_t game_selwin = (selwin_t)0x473670;
static void __cdecl static_hud_pre(void) {
    if (g_wide_active && G_WIN3D == g_wide3d) game_selwin(g_crop3d);
}
static void __cdecl static_hud_post(void) {
    if (!g_wide_active || G_WIN3D != g_wide3d) return;
    BYTE *src = win_pixels(g_crop3d), *dst = win_pixels(g_wide3d);
    for (int y = 0; y < 480; y++) memcpy(dst + y * g_wideW + g_ox, src + y * 640, 640);
    game_selwin(g_wide3d);
}
static DWORD g_shud_fn = 0x4218d0;
static __declspec(naked) void hook_static_hud(void) {   // replaces call 0x4218d0 at 0x44cdf1
    __asm {
        pushad
        call static_hud_pre
        popad
        call dword ptr [g_shud_fn]
        pushad
        call static_hud_post
        popad
        ret
    }
}
static __declspec(naked) void hook_hud(void) {     // replaces call 0x422ce0 at 0x44cf5a
    __asm {
        pushad
        call after_3d
        popad
        push 0x422ce0
        ret
    }
}
// Sky panorama: 0x43a018 builds a per-column table (0x4fbcf0, count 0x4fcd6c) of texture offsets relative to
// the screen centre, f(k) = S*atan(k/F) for column k. We rebuild it for g_wideW columns with the same S and F
// (fitted from the original 640-column table), so the sky covers the full width and stays aligned.
#include <math.h>
#define SKY_N   (*(long *)0x4fcd6c)
#define SKY_TBL ((long *)0x4fbcf0)
static void __cdecl extend_sky(void) {
    if (!g_wide_active && !g_ox) return;
    if (SKY_N != 640) return;
    double f1 = SKY_TBL[320 + 160], f2 = SKY_TBL[320 + 320];
    if (f1 <= 0 || f2 <= 0) return;
    double r = f2 / f1, lo = 1, hi = 1e7;            // solve atan(320/F)/atan(160/F) = r for F
    for (int i = 0; i < 100; i++) { double F = sqrt(lo * hi); double q = atan(320 / F) / atan(160 / F); if (q > r) lo = F; else hi = F; }
    double F = sqrt(lo * hi), S = f2 / atan(320 / F);
    int half = g_wideW / 2;
    if (2 * half + 1 > (0x4fcd6c - 0x4fbcf0) / 4) return;   // table capacity
    DWORD old; VirtualProtect(SKY_TBL, (2 * half + 1) * 4 + 4, PAGE_READWRITE, &old);
    for (int k = 0; k <= half; k++) {
        long v = (long)floor(S * atan(k / F) + 0.5);
        SKY_TBL[half + k] = v; SKY_TBL[half - k] = -v;
    }
    SKY_N = g_wideW;
    dlog("sky table widened: F=%.1f S=%.1f (f(320)=%.0f -> f(%d)=%ld)", F, S, f2, half, SKY_TBL[2 * half]);
}
static DWORD g_skytab_fn = 0x43a018;
static __declspec(naked) void hook_skytab(void) {   // replaces call 0x43a018 at 0x4051da
    __asm {
        call dword ptr [g_skytab_fn]
        pushad
        call extend_sky
        popad
        ret
    }
}
// Camera viewport table (12 entries of 10 dwords at 0x4b7328): id, zoom, cx_off, cy_off, projW, projH, x, y, w, h.
static void widen_views(void) {
    DWORD *t = (DWORD *)0x4b7328, old;
    VirtualProtect(t, 12 * 40, PAGE_READWRITE, &old);
    for (int i = 0; i < 12; i++) {
        DWORD *e = t + i * 10;
        if (e[6] == 0 && e[8] == 640) { e[8] = g_wideW; e[2] += g_ox; }   // full-width view: widen, keep centre
        else if (!g_noinset) e[6] += g_ox;                               // inset view: shift to stay centred
    }
    VirtualProtect(t, 12 * 40, old, &old);
}

// ======================= XInput gamepad =======================
// The game reads joystick 0 through WinMM (axes X,Y,Z,R + buttons; menus are joystick-navigable too).
// When an XInput pad is connected we present it as that joystick:
//   X = left stick X (or D-pad), Y = throttle/brake: RT/stick up/D-pad up -> 0, LT/stick down/D-pad down -> 65535
//   buttons: A=1 B=2 X=3 Y=4 LB=5 RB=6, plus keyboard shortcuts posted to the game window:
//   Start=Esc (pause/menu), Back=C (camera), RB=A (gear up), LB=Z (gear down), Y=H (horn)
// Without an XInput pad the real WinMM joysticks are passed through (wheels etc. keep working).
typedef struct { WORD buttons; BYTE lt, rt; SHORT lx, ly, rx, ry; } XPAD;
typedef struct { DWORD packet; XPAD pad; } XSTATE;
typedef DWORD (WINAPI *XIGS_t)(DWORD, XSTATE *);
static XIGS_t pXInputGetState;
static int g_pad = -1;                 // XInput user index in use, -1 = none
static XPAD g_padstate; static DWORD g_packet, g_xierr;
typedef MMRESULT (WINAPI *jgpe_t)(UINT, LPJOYINFOEX);
typedef MMRESULT (WINAPI *jgdc_t)(UINT_PTR, LPJOYCAPSA, UINT);
typedef UINT (WINAPI *jgnd_t)(void);
static jgpe_t Real_joyGetPosEx; static jgdc_t Real_joyGetDevCapsA; static jgnd_t Real_joyGetNumDevs;

static int pad_poll(void) {
    if (g_debug) {   // debug: fake pad from nfs1fix.pad ("buttons lt rt lx ly", hex buttons)
        FILE *f = fopen("nfs1fix.pad", "r");
        if (f) {
            unsigned b = 0; int lt = 0, rt = 0, lx = 0, ly = 0;
            fscanf(f, "%x %d %d %d %d", &b, &lt, &rt, &lx, &ly); fclose(f);
            memset(&g_padstate, 0, sizeof g_padstate);
            g_padstate.buttons = (WORD)b; g_padstate.lt = (BYTE)lt; g_padstate.rt = (BYTE)rt;
            g_padstate.lx = (SHORT)lx; g_padstate.ly = (SHORT)ly;
            return 1;
        }
    }
    if (!pXInputGetState) return 0;
    XSTATE st;
    if (g_pad >= 0 && (g_xierr = pXInputGetState(g_pad, &st)) == 0) { g_padstate = st.pad; g_packet = st.packet; return 1; }
    for (int i = 0; i < 4; i++) if (pXInputGetState(i, &st) == 0) { g_pad = i; g_padstate = st.pad; return 1; }
    g_pad = -1; return 0;
}
static int axis16(int v) { return v < 0 ? 0 : v > 65535 ? 65535 : v; }
static int deadzone(int v, int dz) {   // SHORT -> -32768..32767 with the dead zone removed
    if (v > dz) return (int)((v - dz) * 32767.0 / (32767 - dz));
    if (v < -dz) return (int)((v + dz) * 32768.0 / (32768 - dz));
    return 0;
}
static void pad_axes(DWORD *x, DWORD *y, DWORD *z, DWORD *r, DWORD *btn) {
    XPAD *p = &g_padstate; WORD b = p->buttons;
    int sx = deadzone(p->lx, 7849), sy = deadzone(p->ly, 7849);
    if (b & 0x0004) sx = -32768;
    if (b & 0x0008) sx = 32767;                                          // D-pad left/right
    int up = p->rt * 32767 / 255, down = p->lt * 32768 / 255;
    if (sy > up) up = sy;
    if (-sy > down) down = -sy;
    if (b & 0x0001) up = 32767;
    if (b & 0x0002) down = 32768;                                        // D-pad up/down
    *x = axis16(32768 + sx);
    *y = axis16(32768 - up + down);
    *z = axis16(65535 - p->rt * 257);                                    // RT alone (separate gas axis)
    *r = axis16(65535 - p->lt * 257);                                    // LT alone (separate brake axis)
    DWORD o = 0;
    if (b & 0x1000) o |= 1;
    if (b & 0x2000) o |= 2;
    if (b & 0x4000) o |= 4;
    if (b & 0x8000) o |= 8;
    if (b & 0x0100) o |= 16;
    if (b & 0x0200) o |= 32;
    *btn = o;
}
static UINT WINAPI My_joyGetNumDevs(void) {
    UINT n = Real_joyGetNumDevs();
    return n < 1 ? 1 : n;
}
static MMRESULT WINAPI My_joyGetDevCapsA(UINT_PTR id, LPJOYCAPSA c, UINT sz) {
    if (id == 0 && pad_poll()) {
        memset(c, 0, sz);
        c->wMid = 0x45e; c->wPid = 0x28e; strcpy(c->szPname, "XInput Gamepad");
        c->wXmax = c->wYmax = c->wZmax = c->wRmax = 65535;
        c->wNumButtons = 6; c->wPeriodMin = 10; c->wPeriodMax = 1000;
        c->wCaps = JOYCAPS_HASZ | JOYCAPS_HASR; c->wMaxAxes = 4; c->wNumAxes = 4; c->wMaxButtons = 6;
        return JOYERR_NOERROR;
    }
    return Real_joyGetDevCapsA(id, c, sz);
}
static volatile LONG g_njoy, g_njoyreal;
static MMRESULT WINAPI My_joyGetPosEx(UINT id, LPJOYINFOEX j) {
    g_njoy++;
    if (g_debug && (g_njoy % 300) == 1) dlog("joyGetPosEx #%ld id %u pad %d tid %lu real %ld | pkt %lu err %lu btn %x lx %d ly %d lt %d rt %d", g_njoy, id, g_pad, GetCurrentThreadId(), g_njoyreal, g_packet, g_xierr, g_padstate.buttons, g_padstate.lx, g_padstate.ly, g_padstate.lt, g_padstate.rt);
    if (id == 0 && pad_poll()) {
        DWORD x, y, z, r, b; pad_axes(&x, &y, &z, &r, &b);
        if (GetTickCount() - g_lastframe >= 300) {   // menus are driven by posted keys (pad_thread): stay neutral
            x = y = 32768; z = r = 65535; b = 0;
        } else {                                     // race: 1 = gear up (RB), 2 = gear down (LB), 8 = handbrake (X)
            WORD pb = g_padstate.buttons; b = 0;
            if (pb & 0x4000) b |= 8;
        }
        j->dwXpos = x; j->dwYpos = y; j->dwZpos = z; j->dwRpos = r; j->dwUpos = j->dwVpos = 32768;
        j->dwButtons = b; j->dwButtonNumber = 0;
        for (DWORD t = b; t; t >>= 1) j->dwButtonNumber += t & 1;
        j->dwPOV = JOY_POVCENTERED;
        if (g_debug) { static DWORD lastb = 99, lastx = 0; if (b != lastb || (x != lastx)) { dlog("joy: flags %lx x %lu y %lu z %lu r %lu b %lx", j->dwFlags, x, y, z, r, b); lastb = b; lastx = x; } }
        return JOYERR_NOERROR;
    }
    g_njoyreal++;
    MMRESULT rr = Real_joyGetPosEx(id, j);
    if (g_debug && (g_njoyreal % 100) == 1) dlog("real joyGetPosEx id %u -> %u x %lu y %lu b %lx", id, rr, j->dwXpos, j->dwYpos, j->dwButtons);
    return rr;
}
// Shortcut keys: posted to the game's window (its WndProc keeps a scancode table / key queue).
static void post_key(BYTE vk, BYTE sc, int down) {
    HWND h = *(HWND *)0x52d2f8; if (!h) return;
    LPARAM lp = 1 | (sc << 16) | (down ? 0 : (3u << 30));
    PostMessageA(h, down ? WM_KEYDOWN : WM_KEYUP, vk, lp);
    if (down && vk == VK_RETURN) PostMessageA(h, WM_CHAR, 13, lp);   // text fields (name entry) want WM_CHAR
    if (g_debug) dlog("pad key %c %s", vk == VK_ESCAPE ? 'E' : vk, down ? "down" : "up");
}
static DWORD WINAPI pad_thread(LPVOID p) {
    static const struct { WORD mask; BYTE vk, sc; } map[] = {
        { 0x0010, VK_ESCAPE, 0x01 },   // Start -> Esc
        { 0x0020, 'C', 0x2E },          // Back  -> C (camera)
        { 0x0200, 'A', 0x1E },          // RB    -> A (gear up)
        { 0x0100, 'Z', 0x2C },          // LB    -> Z (gear down)
        { 0x8000, 'H', 0x23 },          // Y     -> H (horn)
    };
    // menus only (no race frame in the last 300 ms): A=Enter, B=Esc, D-pad=arrows
    static const struct { WORD mask; BYTE vk, sc; } menumap[] = {
        { 0x1000, VK_RETURN, 0x1C }, { 0x2000, VK_ESCAPE, 0x01 },
        { 0x0001, VK_UP, 0x48 }, { 0x0002, VK_DOWN, 0x50 }, { 0x0004, VK_LEFT, 0x4B }, { 0x0008, VK_RIGHT, 0x4D },
    };
    WORD prev = 0; DWORD held_since = 0, last_rep = 0;
    for (;;) {
        Sleep(10);
        if (!pad_poll()) { prev = 0; Sleep(500); continue; }
        WORD b = g_padstate.buttons;
        // left stick acts as a D-pad in menus
        if (g_padstate.ly > 16000) b |= 0x0001;
        if (g_padstate.ly < -16000) b |= 0x0002;
        if (g_padstate.lx < -16000) b |= 0x0004;
        if (g_padstate.lx > 16000) b |= 0x0008;
        if (g_debug && b != prev) dlog("pad buttons %04x", b);
        for (int i = 0; i < sizeof map / sizeof map[0]; i++) {
            if ((b & map[i].mask) && !(prev & map[i].mask)) post_key(map[i].vk, map[i].sc, 1);
            if (!(b & map[i].mask) && (prev & map[i].mask)) post_key(map[i].vk, map[i].sc, 0);
        }
        int in_race = GetTickCount() - g_lastframe < 300;
        // automatic gearbox starts in Neutral and needs a gear-up to engage Drive: do it when the pad's gas is pressed
        if (in_race && g_padstate.rt > 100 && *(int *)0x513e70 >= 300) {
            static DWORD last_auto; DWORD t = GetTickCount();
            int idx = *(int *)0x4fbb08; DWORD car = (idx >= 0 && idx < 8) ? *(DWORD *)(0x509e1c + idx * 4) : 0;
            if (car && !IsBadReadPtr((void *)(car + 0x3e9), 4) && *(int *)(car + 0x3e9) == 2 && t - last_auto > 500) {
                last_auto = t; post_key('A', 0x1E, 1); Sleep(40); post_key('A', 0x1E, 0);
            }
        }
        for (int i = 0; i < sizeof menumap / sizeof menumap[0]; i++) {
            if ((b & menumap[i].mask) && !(prev & menumap[i].mask) && !in_race) post_key(menumap[i].vk, menumap[i].sc, 1);
            if (!(b & menumap[i].mask) && (prev & menumap[i].mask)) post_key(menumap[i].vk, menumap[i].sc, 0);
        }
        // auto-repeat for held directions in menus
        WORD dirs = b & 0x000f, now = (WORD)0;
        if (dirs && dirs == (prev & 0x000f) && !in_race) {
            DWORD t = GetTickCount();
            if (!held_since) held_since = t;
            if (t - held_since > 400 && t - last_rep > 150) {
                for (int i = 2; i < 6; i++) if (dirs & menumap[i].mask) post_key(menumap[i].vk, menumap[i].sc, 1);
                last_rep = t;
            }
        } else held_since = 0;
        (void)now;
        prev = b;
    }
}
// Calibration file (GAMEDATA\CONFIG\JOYSTICK.CFG, 0x5c bytes = the block at 0x4fce88) as the game's own
// calibration screen (0x43bbf0) would produce it for our virtual pad: X/Y full range centred, Z/R (pedals)
// resting at max. Written once so the player isn't sent through calibration.
static int fixdiv(int a, int v) { return (int)((((long long)a) << 16) / (((long long)v + 1) << 16)); }
static void write_joystick_cfg(void) {
    char path[MAX_PATH]; GetModuleFileNameA(NULL, path, MAX_PATH);
    char *s = strrchr(path, 0x5c); strcpy(s ? s + 1 : path, "GAMEDATA\\CONFIG\\JOYSTICK.CFG");
    if (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES) return;
    long c[23] = { 0 };
    long xmin = 0, xc = 32768, xmax = 65535, ymin = 0, yc = 32768, ymax = 65535;
    long zmin = 0, zc = 32768, zmax = 65536, rmin = 0, rmax = 65536;
    long x_lo = xc - xmin, x_hi = xmax - xc, y_lo = yc - ymin, y_hi = ymax - yc;
    long z_lo = zc - zmin, z_hi = zmax - zc;
    c[0] = xmin; c[1] = xc; c[2] = xmax;
    c[5] = (x_lo >> 1) + xmin; c[6] = (x_hi >> 1) + xc;
    c[7] = ymin; c[8] = yc; c[9] = ymax;
    c[12] = (y_lo >> 1) + ymin; c[13] = (y_hi >> 1) + yc;
    c[14] = zmin; c[15] = zc; c[16] = zmax;
    if (x_lo > 0x7ffa) x_lo = 0x7ffa;
    if (x_hi > 0x7ffa) x_hi = 0x7ffa;
    if (y_lo > 0x7ffa) y_lo = 0x7ffa;
    if (y_hi > 0x7ffa) y_hi = 0x7ffa;
    if (z_lo > 0x7ffa) z_lo = 0x7ffa;
    c[3] = fixdiv(0x230000, x_lo); c[4] = fixdiv(0x230000, x_hi);
    c[10] = fixdiv(0x230000, y_lo); c[11] = fixdiv(0x230000, y_hi);
    c[17] = fixdiv(0x230000, z_lo); c[18] = fixdiv(0x260000, z_hi);
    c[19] = fixdiv(0x240000, ((zmax - zmin) >> 1) - 1);
    c[20] = rmin; c[21] = rmax;
    c[22] = fixdiv(0x240000, ((rmax - rmin) >> 1) - 1);
    FILE *f = fopen(path, "wb");
    if (f) { fwrite(c, 1, sizeof c, f); fclose(f); dlog("wrote %s", path); }
}
static void setup_gamepad(void) {
    HMODULE x = LoadLibraryA("xinput1_4.dll");
    if (!x) x = LoadLibraryA("xinput1_3.dll");
    if (!x) x = LoadLibraryA("xinput9_1_0.dll");
    if (x) pXInputGetState = (XIGS_t)GetProcAddress(x, "XInputGetState");
    if (!pXInputGetState) { dlog("XInput not available"); return; }
    hook_iat("WINMM.dll", "joyGetNumDevs", My_joyGetNumDevs, (void **)&Real_joyGetNumDevs);
    hook_iat("WINMM.dll", "joyGetDevCapsA", My_joyGetDevCapsA, (void **)&Real_joyGetDevCapsA);
    hook_iat("WINMM.dll", "joyGetPosEx", My_joyGetPosEx, (void **)&Real_joyGetPosEx);
    CreateThread(NULL, 0, pad_thread, NULL, 0, NULL);
    write_joystick_cfg();
    dlog("XInput gamepad support enabled (pad %s)", pad_poll() ? "connected" : "not connected");
}

// ======================= mouse =======================
// The game takes mouse positions straight from WM_MOUSE* client coordinates as 640x480 screen coordinates.
// The real client area shows the g_wideW x 480 image (scaled by dgVoodoo, aspect kept), with the game's
// 640 area in the middle: map client -> game coordinates before the game's mouse routine (0x4772e8).
typedef void (__cdecl *mouse_t)(int x, int y, int buttons, int down);
static const mouse_t game_mouse = (mouse_t)0x4772e8;
static void __cdecl my_mouse(int x, int y, int buttons, int down) {
    // dgVoodoo keeps the mouse in display-mode coordinates (g_wideW x 480) in both windowed and fullscreen
    // modes, so only the centring offset has to be removed.
    int rx = x;
    if (g_ox) {
        x -= g_ox;
        if (x < 0) x = 0;
        if (x > 639) x = 639;
    }
    if (g_debug) { static DWORD t; if (GetTickCount() - t > 250 || buttons) { dlog("mouse raw %d,%d -> %d,%d b%d", rx, y, x, y, buttons); t = GetTickCount(); } }
    game_mouse(x, y, buttons, down);
}
// The game re-centres / positions the cursor with SetCursorPos in its 640-wide coordinates.
static BOOL WINAPI My_SetCursorPos(int x, int y) { return SetCursorPos(x + g_ox, y); }

// ======================= debug helpers =======================
static DWORD WINAPI shot_thread(LPVOID p) {   // debug: serve shot.req even when the game doesn't flip
    for (;;) {
        Sleep(300);
        if (GetFileAttributesA("shot.req") == INVALID_FILE_ATTRIBUTES) continue;
        Sleep(700);
        if (GetFileAttributesA("shot.req") != INVALID_FILE_ATTRIBUTES && g_primary) dump_frame(g_primary);
    }
}
static DWORD WINAPI debug_thread(LPVOID p) {
    if (GetFileAttributesA("nfs1fix.shotthread") != INVALID_FILE_ATTRIBUTES) CreateThread(NULL, 0, shot_thread, NULL, 0, NULL);
    for (;;) {
        Sleep(3000);
        DWORD cam = *(DWORD *)0x511fe8;
        if (!cam || IsBadReadPtr((void *)cam, 0x40)) continue;
        DWORD v = *(DWORD *)(cam + 0x1c);
        if (!v || IsBadReadPtr((void *)v, 0x60)) continue;
        char line[800]; int o = 0;
        for (int i = 0; i < 10; i++) o += sprintf(line + o, " %lx", ((DWORD *)v)[i]);
        dlog("counts: frame %ld flip %ld lock %ld blt %ld bltfast %ld", g_nframe, g_nflip, g_nlock, g_nblt, g_nfast);
        dlog("view @%08lx:%s | scr %ld x %ld clip %ld..%ld %ld..%ld", v, line, *(long *)0x51201c, *(long *)0x512020,
             *(long *)0x51202c, *(long *)0x512024, *(long *)0x512030, *(long *)0x512028);
    }
}
static void debug_nops(void) {   // NOP out call instructions listed (hex VA per line) in nfs1fix.nop
    FILE *f = fopen("nfs1fix.nop", "r"); char ln[64];
    while (f && fgets(ln, sizeof ln, f)) {
        DWORD va = strtoul(ln, NULL, 16);
        if (va > 0x401000 && va < 0x4ad000 && *(BYTE *)va == 0xE8) { BYTE n[5] = {0x90,0x90,0x90,0x90,0x90}; patch(va, n, 5); dlog("nop %08lx", va); }
    }
    if (f) fclose(f);
}

// ======================= setup =======================
static int check_exe(void) {
    // sanity check: the "%stitle.tgv" string must be where we expect it in this build
    return memcmp((void *)0x4af78c, "%stitle.tgv", 11) == 0;
}

// GAMEDATA\CONFIG\PATHS.DAT (normally written by the installer): 19 x 80-byte absolute data paths.
// Rewritten on every start for the folder the game is in, so the install can be moved freely.
static void write_paths_dat(void) {
    static const char *slots[19] = {
        "gamedata\\config\\", "gamedata\\savegame\\", "frontend\\speech\\", "simdata\\soundbnk\\", "frontend\\music\\",
        "frontend\\art\\", "gamedata\\modem\\", "frontend\\movie\\", "gamedata\\replay\\", "simdata\\misc\\",
        "simdata\\etrackfm\\", "simdata\\ntrackfm\\", "simdata\\slides\\", "simdata\\carfams\\", "simdata\\soundbnk\\",
        "simdata\\carspecs\\", "simdata\\dash\\", "simdata\\misc\\", "frontend\\show\\" };
    char root[MAX_PATH], buf[19 * 80] = { 0 }, path[MAX_PATH];
    GetModuleFileNameA(NULL, root, MAX_PATH);
    char *s = strrchr(root, 0x5c); if (s) s[1] = 0;
    for (int i = 0; i < 19; i++) {
        if (strlen(root) + strlen(slots[i]) >= 80) { dlog("game path too long for PATHS.DAT"); return; }
        strcpy(buf + i * 80, root); strcat(buf + i * 80, slots[i]);
    }
    strcpy(path, root); strcat(path, "GAMEDATA\\CONFIG\\PATHS.DAT");
    FILE *f = fopen(path, "wb");
    if (f) { fwrite(buf, 1, sizeof buf, f); fclose(f); }
}

// ---- crash log: first few access violations with address, module and stack ----
static LONG g_exc;
static LONG CALLBACK crash_veh(EXCEPTION_POINTERS *e) {
    DWORD c = e->ExceptionRecord->ExceptionCode;
    if ((c != 0xC0000005 && c != 0xC000001D) || InterlockedIncrement(&g_exc) > 3) return EXCEPTION_CONTINUE_SEARCH;
    void *a = e->ExceptionRecord->ExceptionAddress; HMODULE m = 0; char mn[MAX_PATH] = "?"; CONTEXT *x = e->ContextRecord;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)a, &m);
    GetModuleFileNameA(m, mn, MAX_PATH);
    dlog("EXCEPTION %08lx at %p (%s+%lx) rw %lu addr %08lx eax %08lx ebx %08lx ecx %08lx edx %08lx esi %08lx edi %08lx",
         c, a, strrchr(mn, 0x5c) ? strrchr(mn, 0x5c) + 1 : mn, (DWORD)a - (DWORD)m,
         (DWORD)e->ExceptionRecord->ExceptionInformation[0], (DWORD)e->ExceptionRecord->ExceptionInformation[1],
         x->Eax, x->Ebx, x->Ecx, x->Edx, x->Esi, x->Edi);
    if ((DWORD)a == 0x48b3d9 && !IsBadReadPtr((void *)x->Eax, 0xb0)) {
        DWORD *s = (DWORD *)x->Eax; char l[1200]; int o = 0;
        for (int i = 0; i < 0x2c; i++) o += sprintf(l + o, " %02x:%08lx", i * 4, s[i]);
        dlog("stream struct:%s", l);
    }
    log_stack("exception", (DWORD *)x->Esp);
    if (g_log) fflush(g_log);
    return EXCEPTION_CONTINUE_SEARCH;
}

// ---- sound diagnostics (log only) ----
typedef HRESULT (WINAPI *DSC_t)(void *, void **, void *);
static DSC_t Real_DirectSoundCreate;
static HRESULT WINAPI My_DirectSoundCreate(void *g, void **ds, void *o) {
    HRESULT r = Real_DirectSoundCreate(g, ds, o); dlog("DirectSoundCreate -> %08lx", r); return r;
}
typedef UINT (WINAPI *WOGN_t)(void);
static WOGN_t Real_waveOutGetNumDevs;
static UINT WINAPI My_waveOutGetNumDevs(void) { UINT n = Real_waveOutGetNumDevs(); dlog("waveOutGetNumDevs -> %u", n); return n; }
typedef MMRESULT (WINAPI *WOO_t)(LPHWAVEOUT, UINT, LPCWAVEFORMATEX, DWORD_PTR, DWORD_PTR, DWORD);
static WOO_t Real_waveOutOpen;
static MMRESULT WINAPI My_waveOutOpen(LPHWAVEOUT h, UINT id, LPCWAVEFORMATEX f, DWORD_PTR cb, DWORD_PTR inst, DWORD fl) {
    MMRESULT r = Real_waveOutOpen(h, id, f, cb, inst, fl);
    dlog("waveOutOpen dev %d fmt %u ch %u %lu Hz %u bit fl %lx -> %u", (int)id, f ? f->wFormatTag : 0, f ? f->nChannels : 0,
         f ? f->nSamplesPerSec : 0, f ? f->wBitsPerSample : 0, fl, r);
    return r;
}

// nfs.cfg (written by the CD installer, read at start): "YESSOUND <NOVIDEO|LOWVIDEO|other> <GERMAN|other> <NOREMOTE|other> ".
// Without it the game runs with sound off. Create it if missing: sound on, no movies (as before), English.
static void write_nfs_cfg(void) {
    char path[MAX_PATH]; GetModuleFileNameA(NULL, path, MAX_PATH);
    char *s = strrchr(path, 0x5c); strcpy(s ? s + 1 : path, "nfs.cfg");
    if (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES) return;
    FILE *f = fopen(path, "w");
    if (f) { fputs("YESSOUND NOVIDEO ENGLISH NOREMOTE \n", f); fclose(f); dlog("created nfs.cfg (sound on)"); }
}

typedef HANDLE (WINAPI *CFA_t)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
static CFA_t Real_CreateFileA;
// The music streamer opens its files with FILE_FLAG_NO_BUFFERING, which needs reads into sector-aligned memory.
// Its buffer is only 128-byte aligned, so on today's disks reads fail at random, the stream parser walks over
// garbage and the game crashes a few seconds after the music starts. Drop the flag (sound was off before, so
// this never showed up).
static HANDLE WINAPI My_CreateFileA(LPCSTR n, DWORD a, DWORD s, LPSECURITY_ATTRIBUTES sa, DWORD d, DWORD f, HANDLE t) {
    HANDLE h = Real_CreateFileA(n, a, s, sa, d, f & ~FILE_FLAG_NO_BUFFERING, t);
    char lo[MAX_PATH] = ""; if (n) { lstrcpynA(lo, n, MAX_PATH); CharLowerA(lo); }
    if (g_debug || strstr(lo, ".as") || strstr(lo, ".eas")) dlog("CreateFileA %s fl %lx -> %p", n, f, h);
    return h;
}

static void apply_patches(void) {
    write_paths_dat();
    hook_iat("KERNEL32.dll", "CreateFileA", My_CreateFileA, (void **)&Real_CreateFileA);
    write_nfs_cfg();
    AddVectoredExceptionHandler(1, crash_veh);
    hook_iat("DSOUND.dll", "DirectSoundCreate", My_DirectSoundCreate, (void **)&Real_DirectSoundCreate);
    hook_iat("WINMM.dll", "waveOutGetNumDevs", My_waveOutGetNumDevs, (void **)&Real_waveOutGetNumDevs);
    hook_iat("WINMM.dll", "waveOutOpen", My_waveOutOpen, (void **)&Real_waveOutOpen);
    // 1. Debug output to a monochrome monitor at physical 0xB0000 crashes on NT: disable it.
    patch32(0x4c787c, 0);
    patch32(0x437585, 0);   // main init: mov edx,2 -> mov edx,0 (stored to the debug level)
    // 1b. copy protection: the game tries to create SIMDATA\CARSPECS\BY_R&T and, if the folder is writable
    //     (i.e. not a CD), zeroes the car's engine power -> stuck in 1st gear. Always take the "can't write" path.
    { BYTE j[5] = { 0x31, 0xC0, 0x90, 0x90, 0x90 }; patch(0x4402f8, j, 5); }   // fopen(...By_R&T, "wb") -> NULL
    // 1c. SetCooperativeLevel(FULLSCREEN|EXCLUSIVE|ALLOWMODEX) fails on modern DirectDraw: drop ALLOWMODEX.
    patch32(0x47ccf0, 0x11);
    // 1d. Race in window creation (relied on Win95 scheduling).
    patch_call(0x49c1c0, wait_window_thread);
    // 2. Memory / disk checks, lock-key injection.
    hook_iat("KERNEL32.dll", "GlobalMemoryStatus", My_GlobalMemoryStatus, NULL);
    hook_iat("KERNEL32.dll", "GetDiskFreeSpaceA", My_GetDiskFreeSpaceA, NULL);
    hook_iat("USER32.dll", "keybd_event", My_keybd_event, NULL);
    // 3. No-CD.
    { char p[MAX_PATH]; GetModuleFileNameA(NULL, p, MAX_PATH); g_gamedrive = p[0]; }
    hook_iat("KERNEL32.dll", "GetDriveTypeA", My_GetDriveTypeA, NULL);
    // 4. DirectDraw fixes + widescreen display.
    //    Width: nfs1fix.ini [Display] Width = 0 (auto, from the desktop aspect) / 640 (off) / 720 / 768 / 856 / 1048.
    //    These widths must be listed in dgVoodoo.conf ExtraEnumeratedResolutions.
    {
        static const int widths[] = { 640, 720, 768, 856, 1048 };   // 4:3, 3:2, 16:10, 16:9, 21:9 (max for the sky table)
        char ini[MAX_PATH]; GetModuleFileNameA(NULL, ini, MAX_PATH);
        char *s = strrchr(ini, 0x5c); strcpy(s ? s + 1 : ini, "nfs1fix.ini");
        int want = GetPrivateProfileIntA("Display", "Width", 0, ini);
        if (want <= 0) {
            int cx = GetSystemMetrics(SM_CXSCREEN), cy = GetSystemMetrics(SM_CYSCREEN);
            want = cy > 0 ? 480 * cx / cy : 640;
        }
        int best = widths[0];
        for (int i = 0; i < 5; i++) if (abs(widths[i] - want) < abs(best - want)) best = widths[i];
        g_wideW = best;
        dlog("display width %d (wanted %d)", g_wideW, want);
    }
    g_ox = (g_wideW - 640) / 2;
    hook_iat("DDRAW.dll", "DirectDrawCreate", My_DirectDrawCreate, (void **)&Real_DirectDrawCreate);
    if (g_ox) { patch_call(0x49ba8e, my_mouse); patch_call(0x49baf6, my_mouse); hook_iat("USER32.dll", "SetCursorPos", My_SetCursorPos, NULL); }
    // 5. XInput gamepads.
    if (GetFileAttributesA("nfs1fix.nopad") == INVALID_FILE_ATTRIBUTES) setup_gamepad();
    // 6. Widescreen 3D.
    if (g_ox && GetFileAttributesA("nfs1fix.no3dwide") == INVALID_FILE_ATTRIBUTES) {
        patch_call(0x44cada, my_create3d);
        patch_call(0x44d28a, hook_frame);
        patch_call(0x44cf5a, hook_hud);
        patch_call(0x4051da, hook_skytab);
        patch_call(0x44cdf1, hook_static_hud);
        g_noinset = GetFileAttributesA("nfs1fix.noinset") != INVALID_FILE_ATTRIBUTES;
        widen_views();
    }
}

// ---- I-Force force-feedback stub API (cdecl) ----
// ---- clean exit ----
// On quit the game destroys its window and its main thread ends, but the process stays: the renderer's (dgVoodoo/
// DXGI) and other helper threads keep it alive for about a minute, then it dies with an access violation.
// Once the game window has existed and is gone, give normal shutdown 3 s, then end the process.
static DWORD WINAPI exit_watch(LPVOID p) {
    volatile HWND *hwnd = (volatile HWND *)0x52d2f8; HWND h;
    while (!(h = *hwnd) || !IsWindow(h)) Sleep(200);
    for (;;) {
        Sleep(200);
        h = *hwnd;
        if (h && IsWindow(h)) continue;
        Sleep(3000);
        h = *hwnd;
        if (h && IsWindow(h)) continue;   // a new window was created meanwhile
        dlog("game window gone, ending process");
        if (g_log) fflush(g_log);
        TerminateProcess(GetCurrentProcess(), 0);
    }
}

__declspec(dllexport) int  __cdecl IF_InitStick(void *p) { return 0; }
__declspec(dllexport) void __cdecl IF_SetJoystickPort(int p) {}
__declspec(dllexport) int  __cdecl IF_Echo(void) { return 0; }
__declspec(dllexport) int  __cdecl IF_Nop(void) { return 0; }

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID r) {
    if (reason == DLL_PROCESS_ATTACH) {
        char path[MAX_PATH]; GetModuleFileNameA(NULL, path, MAX_PATH);
        char *s = strrchr(path, 0x5c); strcpy(s ? s + 1 : path, "nfs1fix.log");
        g_log = fopen(path, "w");
        if (!check_exe()) { dlog("unknown NFS_WIN.EXE build, patches skipped"); return TRUE; }
        g_debug = GetFileAttributesA("nfs1fix.debug") != INVALID_FILE_ATTRIBUTES;
        g_nolegend = GetFileAttributesA("nfs1fix.nolegend") != INVALID_FILE_ATTRIBUTES;
        apply_patches();
        CreateThread(NULL, 0, exit_watch, NULL, 0, NULL);
        if (g_debug) {
            debug_nops();
            patch_jmp(0x49c5e0, game_dbgprintf);
            patch32(0x4c6354, 1);
            g_trace = 1;
            CreateThread(NULL, 0, debug_thread, NULL, 0, NULL);
            dlog("debug mode");
        }
        dlog("patches applied");
    }
    return TRUE;
}
