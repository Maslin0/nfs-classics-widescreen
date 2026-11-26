@echo off
call "%~dp0..\..\tools\vcvars32.bat" || exit /b 1
cd /d "%~dp0"
cl /nologo /O2 /LD /MT glshot.c /link /OUT:glshot.asi user32.lib gdi32.lib || exit /b 1
del *.obj *.exp *.lib 2>nul
