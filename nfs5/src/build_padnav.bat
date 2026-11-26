@echo off
call "%~dp0..\..\tools\vcvars32.bat" || exit /b 1
cd /d "%~dp0"
cl /nologo /O2 /LD /MT padnav.c /link /OUT:..\game\padnav.asi user32.lib || exit /b 1
del *.obj *.exp *.lib 2>nul
