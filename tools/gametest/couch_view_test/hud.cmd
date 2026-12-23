@echo off
setlocal
pushd "%~dp0" || exit /b 1
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto :missing
set "VSPATH="
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%i"
if not defined VSPATH goto :missing
call "%VSPATH%\VC\Auxiliary\Build\vcvars32.bat" >nul || goto :missing
if not exist build mkdir build
cl /nologo /W4 /EHsc /std:c++17 /DWIN32_LEAN_AND_MEAN /DCOUCH_FOUR /I"..\..\..\native\src" /I"..\..\..\native\third_party\minhook\include" /Fo:build\hud.obj /Fe:build\hud.exe hud.cpp
if not "%errorlevel%"=="0" goto :failure
build\hud.exe
if not "%errorlevel%"=="0" goto :failure
cl /nologo /W4 /EHsc /std:c++17 /DWIN32_LEAN_AND_MEAN /DCOUCH_FOUR /I"..\..\..\native\src" /I"..\..\..\native\third_party\minhook\include" /Fo:build\ /Fe:build\actions.exe actions.cpp service.cpp
if not "%errorlevel%"=="0" goto :failure
build\actions.exe
if not "%errorlevel%"=="0" goto :failure
popd
exit /b 0
:missing
echo MSVC C++ x86 Build Tools and Windows SDK required.
:failure
popd
exit /b 1
