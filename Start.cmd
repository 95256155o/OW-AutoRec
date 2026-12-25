@echo off
setlocal
cd /d "%~dp0"
title OW AutoRec - Starting
echo [OW AutoRec] Starting...
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0Status.ps1" %*
if errorlevel 1 pause
