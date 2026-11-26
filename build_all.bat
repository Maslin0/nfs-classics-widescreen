@echo off
rem Builds every patch component into <part>\game\ (copy that folder's contents over the game install).
setlocal
call "%~dp0nfs1se\src\build.bat" || goto :fail
call "%~dp0nfs2se\src\build.bat" || goto :fail
call "%~dp0nfs5\src\build_cdsfix.bat" || goto :fail
call "%~dp0nfs5\src\build_wsfix.bat" || goto :fail
call "%~dp0nfs5\src\build_padnav.bat" || goto :fail
echo All built.
exit /b 0
:fail
echo Build failed.
exit /b 1
