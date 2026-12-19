@echo off
setlocal EnableExtensions DisableDelayedExpansion
if not "%~2"=="" goto usage
if not "%~1"=="" if /i not "%~1"=="--keep-cache" goto usage
cd /d "%~dp0.." || exit /b 1

call "%~dp0msvc-env.bat" || exit /b 1

if not defined NAPPGUI_ROOT set "NAPPGUI_ROOT=%CD%\build\ui-native\nappgui-sdk-msvc-env"
if not defined NAPPGUI_SOURCE set "NAPPGUI_SOURCE=%CD%\..\nappgui_src"
if not exist "%NAPPGUI_ROOT%\Release\lib\osapp.lib" (
  echo ERROR: NAppGUI SDK not found at "%NAPPGUI_ROOT%". 1>&2
  echo Build it with NAPPGUI_DEMO=OFF and NAPPGUI_WEB=OFF first. 1>&2
  exit /b 1
)

set "BUILD_DIR=build\package-verse-nappgui"
set "BIN_DIR=%BUILD_DIR%\apps\desktop\nappgui"
set "BUILD_EXE=verse-nappgui.exe"
set "PACKAGE_EXE=dist\verse-nappgui.exe"

echo [1/2] Building the Windows x64 NAppGUI frontend...
cmake -S . -B "%BUILD_DIR%" -G Ninja ^
  -DCMAKE_C_COMPILER=cl ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded ^
  -DAETHER_BUILD_FRAMEWORK=ON ^
  -DAETHER_BUILD_VERSE=ON ^
  -DVERSE_BUILD_NAPPGUI=ON ^
  -DNAPPGUI_ROOT="%NAPPGUI_ROOT%" ^
  -DNAPPGUI_SOURCE="%NAPPGUI_SOURCE%" || exit /b 1
cmake --build "%BUILD_DIR%" --target verse_nappgui -j 6 || exit /b 1

if not exist "dist\" mkdir "dist" || exit /b 1
echo [2/2] Copying the standalone NAppGUI executable...
copy /y "%BIN_DIR%\%BUILD_EXE%" "%PACKAGE_EXE%" >nul || exit /b 1
echo EXE: %PACKAGE_EXE%
if /i not "%~1"=="--keep-cache" (
  cmake --build "%BUILD_DIR%" --target clean || goto cleanup_failed
)
exit /b 0

:cleanup_failed
echo ERROR: The executable is available at "%PACKAGE_EXE%", but build cleanup failed. 1>&2
exit /b 1

:usage
echo Usage: %~nx0 [--keep-cache] 1>&2
exit /b 2
