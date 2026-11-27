// padnav.asi — console-style gamepad control of the NFS5 (Porsche Unleashed, Verok 1.06) front end.
//
// How the front end takes mouse input: the menu cursor position comes from WM_MOUSEMOVE messages (640x480
// units) and clicks from WM_LBUTTONDOWN/UP; the game keeps the cursor in globals (x 0x69E07C, y 0x69E080).
// The menu buttons on screen are found by Drivers\wsfix\wsfix.dll from the drawn frame (WSFIX_Buttons).
//
// Pad:
//   menus      D-pad / left stick: jump to the next button in that direction   A: press the button
//              B: back   X or Start: RACE   Y: options   right stick: free cursor (Xidi)
//   race       Start: pause (driving itself is Xidi)
//   pause      D-pad + A: choose   B or Start: resume
// Everything is sent as window messages to the game window: no global input.
#include <windows.h>
#include <stdio.h>
#include <math.h>

static FILE *g_log;
static void L(const char *fmt, ...) {
    if (!g_log) return; va_list a; va_start(a, fmt); vfprintf(g_log, fmt, a); va_end(a); fputc('\n', g_log); fflush(g_log);
}

typedef struct { float x0, y0, x1, y1; int hover; } BRECT;
typedef int (__stdcall *WSB_t)(BRECT *, int, int *, int *);
typedef struct { WORD b; BYTE lt, rt; SHORT lx, ly, rx, ry; } PAD;
typedef struct { DWORD pkt; PAD g; } XSTATE;
typedef DWORD (WINAPI *XGS_t)(DWORD, XSTATE *);

#define CUR_X ((volatile int *)0x69E07C)
#define CUR_Y ((volatile int *)0x69E080)
#define XB_UP 0x0001
#define XB_DOWN 0x0002
#define XB_LEFT 0x0004
#define XB_RIGHT 0x0008
#define XB_START 0x0010
#define XB_A 0x1000
#define XB_B 0x2000
#define XB_X 0x4000
#define XB_Y 0x8000

static HWND g_wnd;
static BOOL CALLBACK enum_cb(HWND h, LPARAM lp) {
    DWORD pid; GetWindowThreadProcessId(h, &pid);
    if (pid == GetCurrentProcessId() && IsWindowVisible(h)) { *(HWND *)lp = h; return FALSE; }
    return TRUE;
}
static HWND game_wnd(void) { if (!g_wnd || !IsWindow(g_wnd)) { g_wnd = NULL; EnumWindows(enum_cb, (LPARAM)&g_wnd); } return g_wnd; }

static int cur_ok(void) { return !IsBadReadPtr((void *)CUR_X, 8) && *CUR_X >= 0 && *CUR_X <= 8192 && *CUR_Y >= 0 && *CUR_Y <= 8192; }
// The game takes the WM_MOUSEMOVE coordinates as its cursor position. Windows also sends it the real mouse
// position from time to time, so the system cursor is put on the same client point (only while the game window
// is in front), otherwise the menu cursor would jump back.
static void post_move(int x, int y) {
    HWND h = game_wnd(); if (!h) return;
    POINT pt = { x, y };
    if (GetForegroundWindow() == h && ClientToScreen(h, &pt)) SetCursorPos(pt.x, pt.y);
    PostMessageA(h, WM_MOUSEMOVE, 0, MAKELPARAM(x, y));
}
// While padnav presses the button, GetKeyState / GetAsyncKeyState(VK_LBUTTON) report it as down: posted
// messages do not change the key state the game may check.
static volatile LONG g_fake_lbtn; static LONG n_gks, n_gaks;
typedef SHORT (WINAPI *GKS_t)(int); static GKS_t oGKS, oGAKS;
static SHORT WINAPI my_GKS(int vk) { if (vk == VK_LBUTTON) { InterlockedIncrement(&n_gks); if (g_fake_lbtn) return (SHORT)0x8001; } return oGKS(vk); }
static SHORT WINAPI my_GAKS(int vk) { if (vk == VK_LBUTTON) { InterlockedIncrement(&n_gaks); if (g_fake_lbtn) return (SHORT)0x8001; } return oGAKS(vk); }
static void post_key(UINT vk) {
    HWND h = game_wnd(); if (!h) return; UINT sc = MapVirtualKeyA(vk, 0);
    PostMessageA(h, WM_KEYDOWN, vk, 1 | (sc << 16)); Sleep(100); PostMessageA(h, WM_KEYUP, vk, 0xC0000001 | (sc << 16));
}
static void post_click(int x, int y) {
    HWND h = game_wnd(); if (!h) return;
    post_move(x, y);
    // a tooltip shown over the button swallows the next click: a small move hides it first
    PostMessageA(h, WM_MOUSEMOVE, 0, MAKELPARAM(x + 2, y)); Sleep(50);
    PostMessageA(h, WM_MOUSEMOVE, 0, MAKELPARAM(x, y)); Sleep(50);
    g_fake_lbtn = 1;
    PostMessageA(h, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, y)); Sleep(150);   // a shorter press can fall into one frame and get lost
    PostMessageA(h, WM_LBUTTONUP, 0, MAKELPARAM(x, y));
    Sleep(50); g_fake_lbtn = 0;
}

// next button from (cx,cy) in direction (dx,dy): distance to its near edge + 2.5 x sideways distance
// Buttons in the same row (left/right) or column (up/down) as the current one come first: the main menu is a
// staircase, and "right" should go to the button beside, not to the next step up.
static int pick(BRECT *b, int n, float cx, float cy, int dx, int dy) {
    int cur = -1;
    for (int i = 0; i < n; i++) if (cx >= b[i].x0 && cx <= b[i].x1 && cy >= b[i].y0 && cy <= b[i].y1) cur = i;
    float s0 = cur >= 0 ? (dx ? b[cur].y0 : b[cur].x0) : (dx ? cy : cx), s1 = cur >= 0 ? (dx ? b[cur].y1 : b[cur].x1) : (dx ? cy : cx);
    int best = -1; float bs = 1e9f;
    for (int pass = 0; pass < 2 && best < 0; pass++) {
        for (int i = 0; i < n; i++) {
            if (i == cur) continue;
            float bx = (b[i].x0 + b[i].x1) * 0.5f, by = (b[i].y0 + b[i].y1) * 0.5f, fwd, side;
            float t0 = dx ? b[i].y0 : b[i].x0, t1 = dx ? b[i].y1 : b[i].x1;
            if (pass == 0 && (t1 < s0 || t0 > s1)) continue;          // first pass: same row / column only
            if (dx) { fwd = dx > 0 ? bx - cx : cx - bx; side = fabsf(by - cy); }
            else    { fwd = dy > 0 ? by - cy : cy - by; side = fabsf(bx - cx); }
            if (fwd <= 4.0f) continue;
            float s = fwd + 2.5f * side;
            if (s < bs) { bs = s; best = i; }
        }
    }
    return best;
}
static int nearest(BRECT *b, int n, float cx, float cy) {
    int best = -1; float bs = 1e18f;
    for (int i = 0; i < n; i++) {
        float bx = (b[i].x0 + b[i].x1) * 0.5f - cx, by = (b[i].y0 + b[i].y1) * 0.5f - cy, s = bx * bx + by * by;
        if (s < bs) { bs = s; best = i; }
    }
    return best;
}

static XGS_t load_xinput(void) {
    const char *names[] = { "xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll" };
    for (int i = 0; i < 3; i++) {
        HMODULE m = LoadLibraryA(names[i]);
        if (m) { XGS_t f = (XGS_t)GetProcAddress(m, "XInputGetState"); if (f) return f; }
    }
    return NULL;
}

// debug (padnav.test): log mouse messages reaching the game window
static WNDPROC g_oldproc; static DWORD g_t0;
static LRESULT CALLBACK spy_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_LBUTTONDOWN || m == WM_LBUTTONUP || (m == WM_MOUSEMOVE && (GetTickCount() & 0)))
        L("%6lu msg %04x w %lx pos %d,%d cur %d,%d", GetTickCount() - g_t0, m, (DWORD)w, (short)LOWORD(l), (short)HIWORD(l), *CUR_X, *CUR_Y);
    return CallWindowProcA(g_oldproc, h, m, w, l);
}
// ---- name entry (create player screen) ----
// The name box (INPUTBOX at 277,162, 157 wide) shows up in the button list as a yellow box. On that screen the
// 8 driver pictures (createplayer.lay) are added as targets. While the cursor is on the name box:
// up/down = change the current letter, right = next letter, left = delete, A = done (go to the pictures).
// Letters are posted to the game window as WM_CHAR.
static const char g_charset[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -";
static char g_name[24]; static int g_nlen;
static void post_char(int c) { HWND h = game_wnd(); if (h) PostMessageA(h, WM_CHAR, c, 1); Sleep(20); }
static int is_namebox(const BRECT *r) { return fabsf(r->x0 - 277.0f) < 6.0f && fabsf(r->y0 - 162.0f) < 6.0f && r->x1 - r->x0 > 140.0f && r->y1 - r->y0 < 24.0f; }
static void name_edit(int dx, int dy) {
    int ns = (int)sizeof g_charset - 1;
    if (dy) {
        if (g_nlen == 0) { g_name[g_nlen++] = 'A'; post_char('A'); return; }
        const char *pos = strchr(g_charset, g_name[g_nlen - 1]); int i = pos ? (int)(pos - g_charset) : 0;
        i = (i + (dy < 0 ? 1 : ns - 1)) % ns;      // up = next letter, down = previous
        post_char(8); g_name[g_nlen - 1] = g_charset[i]; post_char(g_charset[i]);
    } else if (dx > 0) {
        if (g_nlen < 15) { char c = g_nlen ? g_name[g_nlen - 1] : 'A'; g_name[g_nlen++] = c; post_char(c); }
    } else if (dx < 0) {
        if (g_nlen > 0) g_nlen--;
        post_char(8);
    }
}

static DWORD WINAPI pad_thread(LPVOID p) {
    XGS_t xgs = load_xinput(); WSB_t wsb = NULL;
    if (!xgs) { L("no XInput"); return 0; }
    WORD prev = 0; DWORD next_rep = 0; int held_dir = 0;
    for (;;) {
        Sleep(16);
        if (!wsb) { HMODULE w = GetModuleHandleA("wsfix.dll"); if (w) { wsb = (WSB_t)GetProcAddress(w, "WSFIX_Buttons"); if (!wsb) wsb = (WSB_t)GetProcAddress(w, "_WSFIX_Buttons@16"); if (wsb) L("wsfix found"); } if (!wsb) continue; }
        XSTATE st; DWORD r = 1;
        for (DWORD i = 0; i < 4 && r; i++) r = xgs(i, &st);
        if (r) { prev = 0; continue; }
        WORD btn = st.g.b;
        if (st.g.lx < -20000) btn |= XB_LEFT; if (st.g.lx > 20000) btn |= XB_RIGHT;   // left stick as d-pad
        if (st.g.ly > 20000) btn |= XB_UP; if (st.g.ly < -20000) btn |= XB_DOWN;
        BRECT b[64]; int menu = 0, frame = 0, n = wsb(b, 64, &menu, &frame);
        int namebox = -1; for (int i = 0; i < n; i++) if (menu && is_namebox(&b[i])) namebox = i;
        if (namebox >= 0 && n <= 56)                   // create player screen: the driver pictures are targets too
            for (int row = 0; row < 2; row++) for (int col = 0; col < 4; col++) {
                BRECT f = { 199.0f + col * 63, 208.0f + row * 72, 199.0f + col * 63 + 56, 208.0f + row * 72 + 64, 0 }; b[n++] = f;
            }
        if (namebox < 0) g_nlen = 0;
        HWND h = game_wnd();
        if (h && !g_oldproc && GetFileAttributesA("padnav.test") != INVALID_FILE_ATTRIBUTES) { g_t0 = GetTickCount(); g_oldproc = (WNDPROC)SetWindowLongA(h, GWL_WNDPROC, (LONG)spy_proc); L("spy on %p", h); }
        { static DWORD lt; if (g_oldproc && GetTickCount() - lt > 2000) { lt = GetTickCount(); L("%6lu state menu %d fg %d cur %d,%d n %d btn %04x frame %d gks %ld gaks %ld", lt - g_t0, menu, GetForegroundWindow() == h, *CUR_X, *CUR_Y, n, btn, frame, n_gks, n_gaks); } }
        if (!h || GetForegroundWindow() != h || !cur_ok()) { prev = btn; continue; }
        WORD down = btn & ~prev; prev = btn;
        int overlay = !menu && n > 0;                  // a button panel over a race (pause menu)
        // Start / B work everywhere: menus -> RACE / back, race -> pause, pause panel -> resume
        int top = -1; for (int i = 0; i < n; i++) if (top < 0 || b[i].y0 < b[top].y0) top = i;   // pause: "continue"
        if (down & XB_START) {
            if (menu) post_click(355, 468);
            else if (overlay) post_click((int)((b[top].x0 + b[top].x1) * 0.5f), (int)((b[top].y0 + b[top].y1) * 0.5f));
            else post_key(VK_ESCAPE);
        }
        if (down & XB_B) {
            if (menu) post_click(25, 467);
            else if (overlay) post_click((int)((b[top].x0 + b[top].x1) * 0.5f), (int)((b[top].y0 + b[top].y1) * 0.5f));
        }
        if (!menu && !overlay) continue;
        DWORD now = GetTickCount();
        int dir = btn & (XB_UP | XB_DOWN | XB_LEFT | XB_RIGHT), fire = 0;
        if (dir && (down & dir)) { fire = 1; next_rep = now + 380; held_dir = dir; }
        else if (dir && dir == held_dir && now >= next_rep) { fire = 1; next_rep = now + 140; }
        else if (!dir) held_dir = 0;
        if (fire && n > 0) {
            int dx = (dir & XB_RIGHT) ? 1 : (dir & XB_LEFT) ? -1 : 0, dy = (dir & XB_DOWN) ? 1 : (dir & XB_UP) ? -1 : 0;
            if (dx && dy) dx = 0;                      // diagonal: vertical wins
            float cx = (float)*CUR_X, cy = (float)*CUR_Y;
            if (namebox >= 0 && cx >= b[namebox].x0 && cx <= b[namebox].x1 && cy >= b[namebox].y0 && cy <= b[namebox].y1) {
                name_edit(dx, dy); goto after_dir;
            }
            int on = 0; for (int i = 0; i < n; i++) if (cx >= b[i].x0 && cx <= b[i].x1 && cy >= b[i].y0 && cy <= b[i].y1) on = 1;
            int t = pick(b, n, cx, cy, dx, dy); if (t < 0 && !on) t = nearest(b, n, cx, cy);
            if (g_oldproc) L("dir %d,%d cur %.0f,%.0f on %d n %d -> %d", dx, dy, cx, cy, on, n, t);
            // aim at the left part of the button (labels sit there; combo boxes open their list on the right)
            if (t >= 0 && t == namebox) post_click((int)(b[t].x1 - 6), (int)((b[t].y0 + b[t].y1) * 0.5f));   // focus the box
            else if (t >= 0) post_move((int)(b[t].x0 + (b[t].x1 - b[t].x0) * 0.3f), (int)((b[t].y0 + b[t].y1) * 0.5f));
        }
    after_dir:
        if ((down & XB_A) && namebox >= 0 && *CUR_X >= b[namebox].x0 && *CUR_X <= b[namebox].x1 && *CUR_Y >= b[namebox].y0 && *CUR_Y <= b[namebox].y1) {
            int t = pick(b, n, (float)*CUR_X, (float)*CUR_Y, 0, 1);   // done typing: down to the pictures
            if (t >= 0) post_move((int)((b[t].x0 + b[t].x1) * 0.5f), (int)((b[t].y0 + b[t].y1) * 0.5f));
            down &= ~XB_A;
        }
        if (down & XB_A) { if (g_oldproc) L("%6lu pad A at %d,%d n %d", GetTickCount() - g_t0, *CUR_X, *CUR_Y, n); post_click(*CUR_X, *CUR_Y); }
        if (menu && (down & XB_X)) post_click(355, 468);   // RACE
        if (menu && (down & XB_Y)) post_click(471, 467);   // options
    }
}

// ---- test commands (only with the file padnav.test): padnav.cmd lines "goto x y", "click", "wait ms" ----
static DWORD WINAPI cmd_thread(LPVOID p) {
    for (;;) {
        Sleep(100);
        FILE *f = fopen("padnav.cmd", "r"); if (!f) continue;
        char line[128];
        while (fgets(line, sizeof line, f)) {
            int a, b;
            if (sscanf(line, "goto %d %d", &a, &b) == 2) post_move(a, b);
            else if (!strncmp(line, "click", 5)) post_click(*CUR_X, *CUR_Y);
            else if (sscanf(line, "char %x", &a) == 1) { HWND w = game_wnd(); if (w) PostMessageA(w, WM_CHAR, a, 1); }
            else if (sscanf(line, "key %x", &a) == 1) { HWND w = game_wnd(); if (w) { UINT sc = MapVirtualKeyA(a, 0); PostMessageA(w, WM_KEYDOWN, a, 1 | (sc << 16)); Sleep(120); PostMessageA(w, WM_KEYUP, a, 0xC0000001 | (sc << 16)); } }
            else if (!strncmp(line, "esc", 3)) { HWND w = game_wnd(); if (w) { PostMessageA(w, WM_KEYDOWN, VK_ESCAPE, 0x00010001); Sleep(120); PostMessageA(w, WM_KEYUP, VK_ESCAPE, 0xC0010001); } }
            else if (sscanf(line, "wait %d", &a) == 1) Sleep(a);
            Sleep(100);
        }
        fclose(f); DeleteFileA("padnav.cmd");
    }
}

static void hook_iat(const char *dll, const char *fn, void *nf, void **orig) {
    BYTE *b = (BYTE *)GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    IMAGE_IMPORT_DESCRIPTOR *d = (IMAGE_IMPORT_DESCRIPTOR *)(b + nt->OptionalHeader.DataDirectory[1].VirtualAddress);
    for (; d->Name; d++) {
        if (_stricmp((char *)b + d->Name, dll)) continue;
        IMAGE_THUNK_DATA *o = (IMAGE_THUNK_DATA *)(b + d->OriginalFirstThunk), *t = (IMAGE_THUNK_DATA *)(b + d->FirstThunk);
        for (; o->u1.AddressOfData; o++, t++) {
            if (o->u1.Ordinal & IMAGE_ORDINAL_FLAG) continue;
            if (strcmp((char *)((IMAGE_IMPORT_BY_NAME *)(b + o->u1.AddressOfData))->Name, fn)) continue;
            DWORD old; *orig = (void *)t->u1.Function;
            VirtualProtect(&t->u1.Function, 4, PAGE_READWRITE, &old); t->u1.Function = (DWORD)nf; VirtualProtect(&t->u1.Function, 4, old, &old);
            return;
        }
    }
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID v) {
    if (r == DLL_PROCESS_ATTACH) {
        char exe[MAX_PATH]; GetModuleFileNameA(NULL, exe, MAX_PATH);
        char *s = strrchr(exe, '\\'); if (!s || _stricmp(s + 1, "nfs5.exe")) return TRUE;
        if (GetFileAttributesA("padnav.test") != INVALID_FILE_ATTRIBUTES) g_log = fopen("padnav.log", "w");
        hook_iat("USER32.dll", "GetKeyState", (void *)my_GKS, (void **)&oGKS);
        hook_iat("USER32.dll", "GetAsyncKeyState", (void *)my_GAKS, (void **)&oGAKS);
        CreateThread(NULL, 0, pad_thread, NULL, 0, NULL);
        if (GetFileAttributesA("padnav.test") != INVALID_FILE_ATTRIBUTES) CreateThread(NULL, 0, cmd_thread, NULL, 0, NULL);
        L("padnav loaded");
    }
    return TRUE;
}
