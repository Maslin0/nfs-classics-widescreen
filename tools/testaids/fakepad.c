// Test aid: fake XInput pad. Hot-patches XInputGetState in the xinput DLLs so Xidi reads a pad state
// from fakepad.txt next to the exe: "lx rt lt buttons" (lx -32768..32767, triggers 0..255, buttons hex XINPUT mask).
// Not part of the setup: install only for a test, remove afterwards.
#include <windows.h>
#include <stdio.h>

typedef struct { WORD wButtons; BYTE bLeftTrigger, bRightTrigger; SHORT sThumbLX, sThumbLY, sThumbRX, sThumbRY; } PAD;
typedef struct { DWORD dwPacketNumber; PAD Gamepad; } STATE;

static char path[MAX_PATH];
static DWORD packet; static LONG calls;

static DWORD WINAPI FakeGetState(DWORD idx, STATE *s)
{
    int lx = 0, rt = 0, lt = 0; unsigned b = 0; FILE *f;
    if (InterlockedIncrement(&calls) % 500 == 1) { char q[MAX_PATH]; FILE *g; strcpy(q, path); strcat(q, ".calls"); if ((g = fopen(q, "a")) != NULL) { fprintf(g, "%ld idx %lu\n", calls, idx); fclose(g); } }
    if (idx != 0) return ERROR_DEVICE_NOT_CONNECTED;
    if ((f = fopen(path, "r")) != NULL) { fscanf(f, "%d %d %d %x", &lx, &rt, &lt, &b); fclose(f); }
    ZeroMemory(s, sizeof(*s));
    s->dwPacketNumber = ++packet;
    s->Gamepad.sThumbLX = (SHORT)lx; s->Gamepad.bRightTrigger = (BYTE)rt; s->Gamepad.bLeftTrigger = (BYTE)lt;
    s->Gamepad.wButtons = (WORD)b;
    return 0;
}

static void patch(const char *dll)
{
    HMODULE m = LoadLibraryA(dll); BYTE *p; DWORD old;
    int i;
    if (!m) return;
    for (i = 0; i < 2; i++) {
        p = (BYTE *)GetProcAddress(m, i ? (LPCSTR)100 : "XInputGetState");
        if (!p) continue;
        VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old);
        p[0] = 0xE9; *(DWORD *)(p + 1) = (DWORD)((BYTE *)FakeGetState - (p + 5));
        VirtualProtect(p, 5, old, &old);
    }
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID v)
{
    if (r == DLL_PROCESS_ATTACH) {
        char *s;
        GetModuleFileNameA(NULL, path, MAX_PATH);
        if ((s = strrchr(path, '\\')) != NULL) strcpy(s + 1, "fakepad.txt");
        patch("xinput1_4.dll"); patch("xinput1_3.dll"); patch("xinput9_1_0.dll");
    }
    return TRUE;
}
