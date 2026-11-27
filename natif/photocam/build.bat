@echo off
rem 32-bit DLL with Visual Studio (x86 tools). Output: photocam.dll here; copy it with photocam.txt to Blur_test\amax\dlls.
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars32.bat" >nul || exit /b 1
cd /d "%~dp0"
cl /nologo /O2 /W4 /LD /MT photocam.c /link /DLL /OUT:photocam.dll kernel32.lib user32.lib || exit /b 1
del /q photocam.obj photocam.exp photocam.lib 2>nul
