@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0.." || exit /b 1

call "%~dp0msvc-env.bat"
if errorlevel 1 exit /b 1

if /i "%~1"=="--clean" (
  if exist "build\msvc" rmdir /s /q "build\msvc" || goto cleanup_failed
  if exist "build\msvc" goto cleanup_failed
)

cmake --preset msvc
if errorlevel 1 exit /b 1
cmake --build --preset msvc
if errorlevel 1 exit /b 1
ctest --preset msvc --output-on-failure
if errorlevel 1 exit /b 1
uv run --no-project python tools\check_code.py
if errorlevel 1 exit /b 1
build\msvc\aether_desktop.exe
exit /b %ERRORLEVEL%

:cleanup_failed
echo ERROR: Unable to remove build\msvc. Close active builds or test programs and retry. 1>&2
exit /b 1
