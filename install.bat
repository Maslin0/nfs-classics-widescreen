@echo off
rem NFS classics: true 16:9 + gamepad. Double-click to install (needs the original disc images).
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0installer\install.ps1" %*
