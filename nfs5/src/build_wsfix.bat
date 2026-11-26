@echo off
call "%~dp0..\..\tools\vcvars32.bat" || exit /b 1
cd /d "%~dp0"
cl /nologo /O2 /LD /MT wsfix.c /link /OUT:..\game\Drivers\wsfix\wsfix.dll kernel32.lib user32.lib gdi32.lib || exit /b 1
del *.obj *.exp *.lib 2>nul
