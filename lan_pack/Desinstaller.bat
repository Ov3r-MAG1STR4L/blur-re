@echo off
rem No ( ) block around %~f0: the Blur folder path has parentheses ("Program Files (x86)", "Blur(TM)")
rem that closed the block early, and cmd quit at once (2026-11-28).
net session >nul 2>&1
if errorlevel 1 goto elevate
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0install.ps1" -Uninstall
pause
exit /b
:elevate
set "BAT=%~f0"
powershell -NoProfile -Command "Start-Process -Verb RunAs -FilePath $env:BAT"
exit /b
