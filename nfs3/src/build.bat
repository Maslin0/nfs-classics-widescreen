@echo off
rem Builds drivers\legendfix\legendfix.dll (the button legend proxy) for NFS3.
rem Needs Python with pefile for gen.py (it reads the export list of the real driver).
call "%~dp0..\..\tools\vcvars32.bat" || exit /b 1
cd /d "%~dp0"
python gen.py ..\drivers\nglide\voodoo2a.dll || exit /b 1
cl /nologo /O2 /LD /MT /DLEG_GAME=3 legendfix.c /link /OUT:..\game\drivers\legendfix\legendfix.dll kernel32.lib user32.lib gdi32.lib || exit /b 1
del *.obj *.exp *.lib 2>nul
