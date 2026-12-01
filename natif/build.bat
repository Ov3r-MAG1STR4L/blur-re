@echo off
setlocal

REM ---- Locate and run vcvars32.bat ----
set "VCVARS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars32.bat"
if not exist "%VCVARS%" (
    set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars32.bat"
)
if not exist "%VCVARS%" (
    set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars32.bat"
)
if not exist "%VCVARS%" (
    set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars32.bat"
)
if not exist "%VCVARS%" (
    set "VCVARS=C:\Program Files (x86)\Microsoft Visual Studio\2019\Community\VC\Auxiliary\Build\vcvars32.bat"
)

if not exist "%VCVARS%" (
    echo ERROR: vcvars32.bat not found. Install Visual Studio with C++ workload.
    exit /b 1
)

call "%VCVARS%" >nul || exit /b 1

cd /d "%~dp0"

echo.
echo ==== Building blur_mods.dll (Multi-Manager architecture) ====
echo.

cl /nologo /O2 /W3 /LD /MT ^
    blur_mods.c ^
    modules\railgun\railgun_module.c ^
    common\custom_manager.c ^
    /link /DLL /OUT:blur_mods.dll kernel32.lib winmm.lib

if errorlevel 1 (
    echo.
    echo ==== BUILD FAILED ====
    exit /b 1
)

echo.
echo ==== BUILD OK: blur_mods.dll ====
dir blur_mods.dll
