// debug ASI: hardware write-watch on the game's screen width (0x657a48), logs writer EIP and value
#include <windows.h>
#include <stdio.h>
#include <tlhelp32.h>
static void lg(const char *fmt, ...) { FILE *f = fopen("watch.log", "a"); if (!f) return; va_list a; va_start(a, fmt); vfprintf(f, fmt, a); va_end(a); fputc(10, f); fclose(f); }
static int n;
static LONG CALLBACK veh(EXCEPTION_POINTERS *e) {
    if (e->ExceptionRecord->ExceptionCode == EXCEPTION_SINGLE_STEP && (e->ContextRecord->Dr6 & 3)) {
        if (n++ < 200) lg("eip %08lx a48=%d a4c=%d a50=%d ret=%08lx %08lx", e->ContextRecord->Eip, *(int *)0x657a48, *(int *)0x657a4c, *(int *)0x657a50, ((DWORD *)e->ContextRecord->Esp)[0], ((DWORD *)e->ContextRecord->Esp)[1]);
        e->ContextRecord->Dr6 = 0; return EXCEPTION_CONTINUE_EXECUTION;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
static void arm(HANDLE t) {
    CONTEXT c = { 0 }; c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
    if (GetCurrentThreadId() != GetThreadId(t)) SuspendThread(t);
    GetThreadContext(t, &c);
    c.Dr0 = 0x657a4c; c.Dr1 = 0x657a50; c.Dr7 = (1 << 0) | (1 << 2) | (0xD << 16) | (0xD << 20);  // write, 4 bytes
    SetThreadContext(t, &c);
    if (GetCurrentThreadId() != GetThreadId(t)) ResumeThread(t);
}
static DWORD WINAPI th(void *p) {
    for (int k = 0; k < 3000; k++) {
        HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0); THREADENTRY32 te = { sizeof te };
        for (BOOL ok = Thread32First(s, &te); ok; ok = Thread32Next(s, &te))
            if (te.th32OwnerProcessID == GetCurrentProcessId() && te.th32ThreadID != GetCurrentThreadId()) {
                HANDLE t = OpenThread(THREAD_ALL_ACCESS, FALSE, te.th32ThreadID); if (t) { arm(t); CloseHandle(t); } }
        CloseHandle(s); Sleep(100);
    }
    return 0;
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, void *x) {
    if (r == DLL_PROCESS_ATTACH) { AddVectoredExceptionHandler(1, veh); lg("start w=%d", *(int *)0x657a48); CreateThread(0, 0, th, 0, 0, 0); }
    return TRUE;
}
