// Stub DPLAY.dll for NFS SE on modern Windows: multiplayer via DirectPlay unavailable.
#include <windows.h>
HRESULT WINAPI DirectPlayCreate(void *guid, void **dp, void *outer) { if (dp) *dp = 0; return E_FAIL; }
HRESULT WINAPI DirectPlayEnumerate(void *cb, void *ctx) { return S_OK; }
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, LPVOID p) { return TRUE; }
