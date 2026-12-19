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
cl /nologo /W4 /EHsc /std:c++17 /DWIN32_LEAN_AND_MEAN /I"..\..\..\native\src" /Fobuild\ /Fe:build\test.exe test.cpp menu.cpp
if not "%errorlevel%"=="0" goto :failure
build\test.exe
if not "%errorlevel%"=="0" goto :failure
set "SRC=..\..\..\native\src"
cl /nologo /W4 /EHsc /std:c++17 /DWIN32_LEAN_AND_MEAN /I"%SRC%" /I"..\..\..\native\third_party\minhook\include" /Fobuild\ /Fe:build\flow.exe flow.cpp menu.cpp "%SRC%\couch_home.cpp" "%SRC%\couch_language.cpp"
if not "%errorlevel%"=="0" goto :failure
build\flow.exe
if not "%errorlevel%"=="0" goto :failure
popd
exit /b 0
:missing
echo MSVC C++ x86 Build Tools and Windows SDK required.
:failure
popd
exit /b 1
