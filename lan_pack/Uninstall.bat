@echo off
rem Blur Reversed Maps. No ( ) block around %~dp0: the Blur folder path has parentheses
rem ("Program Files (x86)", "Blur(TM)") that closed the block early and cmd quit at once (2026-11-28).
rem No self-elevation (antivirus): when the game folder is protected, the script says to run as administrator.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0install.ps1" -Uninstall
pause
