@echo off
setlocal
cd /d "%~dp0"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0build-hooks\Build-Local.ps1"
set "RC=%ERRORLEVEL%"
if not "%RC%"=="0" echo BUILD FAILED - send build-error-latest.log
pause
exit /b %RC%
