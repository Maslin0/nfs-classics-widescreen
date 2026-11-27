@echo off
call "%~dp0..\..\tools\vcvars32.bat" || exit /b 1
cd /d "%~dp0"
cl /nologo /O2 /LD /MT dplay.c /link /DEF:dplay.def /OUT:..\game\DPLAY.dll kernel32.lib || exit /b 1
if exist nfs1fix.c cl /nologo /O2 /LD /MT nfs1fix.c /link /DEF:nfs1fix.def /OUT:..\game\IFORCE.DLL kernel32.lib user32.lib winmm.lib xinput9_1_0.lib gdi32.lib || exit /b 1
del *.obj *.exp *.lib 2>nul
