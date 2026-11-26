@echo off
call "%~dp0..\..\tools\vcvars32.bat" || exit /b 1
cd /d "%~dp0"
cl /nologo /O2 /LD /MT fakepad.c /link /OUT:fakepad.asi || exit /b 1
del *.obj *.exp *.lib 2>nul
