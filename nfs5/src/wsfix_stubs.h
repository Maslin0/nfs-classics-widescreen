__declspec(naked) void __stdcall THRASH_about(void) { __asm { inc dword ptr [g_cnt + 0*4] } __asm { jmp dword ptr [g_fn + 0*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_about@0=_THRASH_about@0")
__declspec(naked) void __stdcall THRASH_clearwindow(void) { __asm { inc dword ptr [g_cnt + 1*4] } __asm { jmp dword ptr [g_fn + 1*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_clearwindow@0=_THRASH_clearwindow@0")
__declspec(naked) void __stdcall THRASH_drawline(int p0, int p1) { __asm { inc dword ptr [g_cnt + 3*4] } __asm { jmp dword ptr [g_fn + 3*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_drawline@8=_THRASH_drawline@8")
__declspec(naked) void __stdcall THRASH_drawlinemesh(int p0, int p1, int p2) { __asm { inc dword ptr [g_cnt + 4*4] } __asm { jmp dword ptr [g_fn + 4*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_drawlinemesh@12=_THRASH_drawlinemesh@12")
__declspec(naked) void __stdcall THRASH_drawlinestrip(int p0, int p1, int p2) { __asm { inc dword ptr [g_cnt + 5*4] } __asm { jmp dword ptr [g_fn + 5*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_drawlinestrip@12=_THRASH_drawlinestrip@12")
__declspec(naked) void __stdcall THRASH_drawlinestrip_8(int p0, int p1) { __asm { inc dword ptr [g_cnt + 6*4] } __asm { jmp dword ptr [g_fn + 6*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_drawlinestrip@8=_THRASH_drawlinestrip_8@8")
__declspec(naked) void __stdcall THRASH_drawpoint(int p0) { __asm { inc dword ptr [g_cnt + 7*4] } __asm { jmp dword ptr [g_fn + 7*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_drawpoint@4=_THRASH_drawpoint@4")
__declspec(naked) void __stdcall THRASH_drawpointmesh(int p0, int p1, int p2) { __asm { inc dword ptr [g_cnt + 8*4] } __asm { jmp dword ptr [g_fn + 8*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_drawpointmesh@12=_THRASH_drawpointmesh@12")
__declspec(naked) void __stdcall THRASH_drawpointstrip(int p0, int p1) { __asm { inc dword ptr [g_cnt + 9*4] } __asm { jmp dword ptr [g_fn + 9*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_drawpointstrip@8=_THRASH_drawpointstrip@8")
__declspec(naked) void __stdcall THRASH_drawsprite(int p0, int p1) { __asm { inc dword ptr [g_cnt + 12*4] } __asm { jmp dword ptr [g_fn + 12*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_drawsprite@8=_THRASH_drawsprite@8")
__declspec(naked) void __stdcall THRASH_drawspritemesh(int p0, int p1, int p2) { __asm { inc dword ptr [g_cnt + 13*4] } __asm { jmp dword ptr [g_fn + 13*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_drawspritemesh@12=_THRASH_drawspritemesh@12")
__declspec(naked) void __stdcall THRASH_drawtrifan(int p0, int p1, int p2) { __asm { inc dword ptr [g_cnt + 15*4] } __asm { jmp dword ptr [g_fn + 15*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_drawtrifan@12=_THRASH_drawtrifan@12")
__declspec(naked) void __stdcall THRASH_drawtrifan_8(int p0, int p1) { __asm { inc dword ptr [g_cnt + 16*4] } __asm { jmp dword ptr [g_fn + 16*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_drawtrifan@8=_THRASH_drawtrifan_8@8")
__declspec(naked) void __stdcall THRASH_drawtristrip(int p0, int p1, int p2) { __asm { inc dword ptr [g_cnt + 18*4] } __asm { jmp dword ptr [g_fn + 18*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_drawtristrip@12=_THRASH_drawtristrip@12")
__declspec(naked) void __stdcall THRASH_drawtristrip_8(int p0, int p1) { __asm { inc dword ptr [g_cnt + 19*4] } __asm { jmp dword ptr [g_fn + 19*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_drawtristrip@8=_THRASH_drawtristrip_8@8")
__declspec(naked) void __stdcall THRASH_flushwindow(void) { __asm { inc dword ptr [g_cnt + 20*4] } __asm { jmp dword ptr [g_fn + 20*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_flushwindow@0=_THRASH_flushwindow@0")
__declspec(naked) void __stdcall THRASH_getstate(int p0) { __asm { inc dword ptr [g_cnt + 21*4] } __asm { jmp dword ptr [g_fn + 21*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_getstate@4=_THRASH_getstate@4")
__declspec(naked) void __stdcall THRASH_idle(void) { __asm { inc dword ptr [g_cnt + 22*4] } __asm { jmp dword ptr [g_fn + 22*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_idle@0=_THRASH_idle@0")
__declspec(naked) void __stdcall THRASH_init(void) { __asm { inc dword ptr [g_cnt + 23*4] } __asm { jmp dword ptr [g_fn + 23*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_init@0=_THRASH_init@0")
__declspec(naked) void __stdcall THRASH_is(void) { __asm { inc dword ptr [g_cnt + 24*4] } __asm { jmp dword ptr [g_fn + 24*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_is@0=_THRASH_is@0")
__declspec(naked) void __stdcall THRASH_lockwindow(void) { __asm { inc dword ptr [g_cnt + 25*4] } __asm { jmp dword ptr [g_fn + 25*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_lockwindow@0=_THRASH_lockwindow@0")
__declspec(naked) void __stdcall THRASH_readrect(int p0, int p1, int p2, int p3, int p4) { __asm { inc dword ptr [g_cnt + 27*4] } __asm { jmp dword ptr [g_fn + 27*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_readrect@20=_THRASH_readrect@20")
__declspec(naked) void __stdcall THRASH_restore(void) { __asm { inc dword ptr [g_cnt + 28*4] } __asm { jmp dword ptr [g_fn + 28*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_restore@0=_THRASH_restore@0")
__declspec(naked) void __stdcall THRASH_selectdisplay(int p0) { __asm { inc dword ptr [g_cnt + 29*4] } __asm { jmp dword ptr [g_fn + 29*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_selectdisplay@4=_THRASH_selectdisplay@4")
__declspec(naked) void __stdcall THRASH_setstate(int p0, int p1) { __asm { inc dword ptr [g_cnt + 30*4] } __asm { jmp dword ptr [g_fn + 30*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_setstate@8=_THRASH_setstate@8")
__declspec(naked) void __stdcall THRASH_settexture(int p0) { __asm { inc dword ptr [g_cnt + 31*4] } __asm { jmp dword ptr [g_fn + 31*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_settexture@4=_THRASH_settexture@4")
__declspec(naked) void __stdcall THRASH_sync(int p0) { __asm { inc dword ptr [g_cnt + 33*4] } __asm { jmp dword ptr [g_fn + 33*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_sync@4=_THRASH_sync@4")
__declspec(naked) void __stdcall THRASH_talloc(int p0, int p1, int p2, int p3, int p4) { __asm { inc dword ptr [g_cnt + 34*4] } __asm { jmp dword ptr [g_fn + 34*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_talloc@20=_THRASH_talloc@20")
__declspec(naked) void __stdcall THRASH_tfree(int p0) { __asm { inc dword ptr [g_cnt + 35*4] } __asm { jmp dword ptr [g_fn + 35*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_tfree@4=_THRASH_tfree@4")
__declspec(naked) void __stdcall THRASH_treset(void) { __asm { inc dword ptr [g_cnt + 36*4] } __asm { jmp dword ptr [g_fn + 36*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_treset@0=_THRASH_treset@0")
__declspec(naked) void __stdcall THRASH_tupdate(int p0, int p1, int p2) { __asm { inc dword ptr [g_cnt + 37*4] } __asm { jmp dword ptr [g_fn + 37*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_tupdate@12=_THRASH_tupdate@12")
__declspec(naked) void __stdcall THRASH_unlockwindow(int p0) { __asm { inc dword ptr [g_cnt + 38*4] } __asm { jmp dword ptr [g_fn + 38*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_unlockwindow@4=_THRASH_unlockwindow@4")
__declspec(naked) void __stdcall THRASH_writerect(int p0, int p1, int p2, int p3, int p4) { __asm { inc dword ptr [g_cnt + 40*4] } __asm { jmp dword ptr [g_fn + 40*4] } }
#pragma comment(linker, "/EXPORT:_THRASH_writerect@20=_THRASH_writerect@20")
