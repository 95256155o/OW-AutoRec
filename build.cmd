@echo off
setlocal
cd /d "%~dp0"
if not exist build mkdir build
if not defined VCToolsInstallDir (
 for /f "tokens=*" %%V in ('"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath') do call "%%V\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64
)
set "opts=/nologo /std:c++17 /O2 /EHsc /utf-8 /W4 /MD /DUNICODE /D_UNICODE /DNOMINMAX /Isrc"
if "%~1"=="test" goto test
cl %opts% /LD src\plugin.cpp /Fobuild\plugin.obj /Febuild\ow-autorec.dll /link windowsapp.lib user32.lib gdi32.lib shell32.lib || exit /b 1
if "%~1"=="plugin" exit /b 0
:test
cl %opts% tests\check.cpp /Fobuild\check.obj /Febuild\check.exe /link windowsapp.lib || exit /b 1
build\check.exe
