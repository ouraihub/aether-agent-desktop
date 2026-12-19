@echo off
setlocal EnableExtensions DisableDelayedExpansion
if not "%~2"=="" goto usage
if not "%~1"=="" if /i not "%~1"=="--keep-cache" goto usage
cd /d "%~dp0.." || exit /b 1

set "ZIP_TOOL=%SystemRoot%\System32\tar.exe"
if not exist "%ZIP_TOOL%" (
  echo ERROR: Windows tar.exe is required to create the ZIP. 1>&2
  exit /b 1
)
call "%~dp0msvc-env.bat" || exit /b 1

set "BUILD_DIR=build\package-verse-lvgl"
set "BIN_DIR=%BUILD_DIR%\apps\desktop\lvgl"
set "BUILD_EXE=verse-lvgl.exe"
set "EXE=verse.exe"
set "STAGE_DIR=%BUILD_DIR%\package-stage"
set "ARCHIVE=verse-lvgl-x64.zip"

echo [1/2] Building the Windows x64 LVGL preview...
cmake -S . -B "%BUILD_DIR%" -G Ninja ^
  -DCMAKE_C_COMPILER=cl ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded ^
  -DAETHER_BUILD_FRAMEWORK=ON ^
  -DAETHER_BUILD_VERSE=ON ^
  -DVERSE_BUILD_LVGL=ON || exit /b 1
cmake --build "%BUILD_DIR%" --target verse_lvgl -j 6 || exit /b 1

echo [2/2] Packaging the preview and its license notices...
if not exist "dist\" mkdir "dist" || exit /b 1
if not exist "%STAGE_DIR%\" mkdir "%STAGE_DIR%" || exit /b 1
copy /y "%BIN_DIR%\%BUILD_EXE%" "%STAGE_DIR%\%EXE%" >nul || exit /b 1
"%ZIP_TOOL%" -a -cf "%BUILD_DIR%\%ARCHIVE%" ^
  -C "%CD%\%STAGE_DIR%" "%EXE%" ^
  -C "%CD%\third_party\lvgl" LICENCE.txt ^
  src/stdlib/builtin/LICENSE_SPRINTF.txt src/stdlib/builtin/LICENSE_TLSF.txt ^
  src/libs/tiny_ttf/LICENSE.txt ^
  scripts/generators/built_in_font/font_license/Montserrat/OFL.txt ^
  scripts/generators/built_in_font/font_license/SourceHanSansSC/LICENSE.txt ^
  src/libs/thorvg/LICENSE.txt ^
  -C "%CD%\apps\desktop\lvgl" LICENSE-TOOLBAR-ICONS.txt || exit /b 1
copy /y "%STAGE_DIR%\%EXE%" "dist\%EXE%" >nul || exit /b 1
move /y "%BUILD_DIR%\%ARCHIVE%" "dist\%ARCHIVE%" >nul || exit /b 1

echo EXE: dist\%EXE%
echo ZIP: dist\%ARCHIVE%
if /i not "%~1"=="--keep-cache" (
  cmake --build "%BUILD_DIR%" --target clean || goto cleanup_failed
)
exit /b 0

:cleanup_failed
echo ERROR: Packages are available in dist, but build cleanup failed. 1>&2
exit /b 1

:usage
echo Usage: %~nx0 [--keep-cache] 1>&2
exit /b 2
