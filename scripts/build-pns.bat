@echo off
rem PlayNow Stream viewer: Release build + folder with everything it needs (build\viewer)
rem Needs Visual Studio 2022 Build Tools, Qt 6.11 (msvc2022_64) and, optionally, jom.exe
rem   set QTDIR=C:\Qt\6.11.2\msvc2022_64 & scripts\build-pns.bat
setlocal enableDelayedExpansion
cd /d "%~dp0.."
set ROOT=%cd%
set OBJ=%ROOT%\build\obj
set OUT=%ROOT%\build\viewer
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -products * -latest -property installationPath`) do set VS=%%i
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set PATH=%QTDIR%\bin;%PATH%
if not exist "%ROOT%\libs\windows\lib\x64" powershell -NoProfile -ExecutionPolicy Bypass -File setup-deps.ps1 || exit /b 1
if not exist "%OBJ%" mkdir "%OBJ%"
pushd "%OBJ%"
qmake "%ROOT%\moonlight-qt.pro" || exit /b 1
if defined JOM (set MK="%JOM%" -j %NUMBER_OF_PROCESSORS%) else (set MK=nmake /nologo)
!MK! release || exit /b 1
popd
if exist "%OUT%" rmdir /s /q "%OUT%"
mkdir "%OUT%"
copy /y libs\windows\lib\x64\*.dll "%OUT%" >nul
copy /y "%OBJ%\AntiHooking\release\AntiHooking.dll" "%OUT%" >nul
copy /y app\SDL_GameControllerDB\gamecontrollerdb.txt "%OUT%" >nul
copy /y "%OBJ%\app\release\PlayNowStreamView.exe" "%OUT%" >nul || exit /b 1
windeployqt --dir "%OUT%" --release --qmldir app\gui --no-opengl-sw --no-compiler-runtime --no-sql --no-system-d3d-compiler --no-system-dxc-compiler --skip-plugin-types qmltooling,generic --no-ffmpeg --no-quickcontrols2fusion --no-quickcontrols2imagine --no-quickcontrols2universal --no-quickcontrols2fusionstyleimpl --no-quickcontrols2imaginestyleimpl --no-quickcontrols2universalstyleimpl --no-quickcontrols2windowsstyleimpl --no-quickcontrols2fluentwinui3styleimpl "%OBJ%\app\release\PlayNowStreamView.exe" >nul || exit /b 1
for %%d in (Fusion Imagine Universal Windows FluentWinUI3) do if exist "%OUT%\qml\QtQuick\Controls\%%d" rmdir /s /q "%OUT%\qml\QtQuick\Controls\%%d"
if exist "%OUT%\qml\QtQuick\NativeStyle" rmdir /s /q "%OUT%\qml\QtQuick\NativeStyle"
del /q "%OUT%\icuuc.dll" 2>nul
for /d %%i in ("%VS%\VC\Redist\MSVC\*") do if exist "%%i\x64\Microsoft.VC143.CRT" copy /y "%%i\x64\Microsoft.VC143.CRT\*.dll" "%OUT%" >nul
copy /y LICENSE "%OUT%\LICENSE.txt" >nul
echo ok: %OUT%
