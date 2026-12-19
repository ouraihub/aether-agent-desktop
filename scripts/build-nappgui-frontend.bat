@echo off
setlocal EnableExtensions DisableDelayedExpansion
if not "%~2"=="" goto usage
if not "%~1"=="" if /i not "%~1"=="--clean-after" goto usage
cd /d "%~dp0.." || exit /b 1

call "%~dp0msvc-env.bat"
if errorlevel 1 exit /b 1

if not defined NAPPGUI_ROOT set "NAPPGUI_ROOT=%CD%\build\ui-native\nappgui-sdk-msvc-env"
if not defined NAPPGUI_SOURCE set "NAPPGUI_SOURCE=%CD%\..\nappgui_src"
if not exist "%NAPPGUI_ROOT%\Release\lib\osapp.lib" (
  echo ERROR: NAppGUI SDK not found at "%NAPPGUI_ROOT%". 1>&2
  echo Build it with NAPPGUI_DEMO=OFF and NAPPGUI_WEB=OFF first. 1>&2
  exit /b 1
)

set "BUILD_DIR=build\verse-nappgui-msvc"
cmake -S . -B "%BUILD_DIR%" -G Ninja ^
  -DAETHER_BUILD_FRAMEWORK=ON ^
  -DAETHER_BUILD_VERSE=ON ^
  -DVERSE_BUILD_NAPPGUI=ON ^
  -DNAPPGUI_ROOT="%NAPPGUI_ROOT%" ^
  -DNAPPGUI_SOURCE="%NAPPGUI_SOURCE%" ^
  -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 exit /b 1

cmake --build "%BUILD_DIR%" --target verse_nappgui -j 6
if errorlevel 1 exit /b 1

echo Built %BUILD_DIR%\apps\desktop\nappgui\verse-nappgui.exe
if /i "%~1"=="--clean-after" (
  cmake --build "%BUILD_DIR%" --target clean || goto cleanup_failed
)
exit /b 0

:cleanup_failed
echo ERROR: Preview EXE is available in build\ui-native\windows-demo, but build cleanup failed. 1>&2
exit /b 1

:usage
echo Usage: %~nx0 [--clean-after] 1>&2
exit /b 2
