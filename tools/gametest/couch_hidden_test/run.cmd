@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0" || exit /b 1
set "CL="
set "_CL_="
set "LINK="
set "_LINK_="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto :missing
set "VSPATH="
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%i"
if not defined VSPATH goto :missing
call "%VSPATH%\VC\Auxiliary\Build\vcvars32.bat" >nul || goto :missing
if not exist build mkdir build || goto :failure
set "OUT=build\run-%RANDOM%-%RANDOM%"
mkdir "%OUT%" || goto :failure
echo Output directory %OUT%
set "FLAGS=/nologo /W4 /Gy /EHsc /std:c++17 /O2 /MT /I..\..\..\native\src /I..\..\..\native\third_party\minhook\include"
cl %FLAGS% /Fo:"%OUT%\input.obj" /Fe:"%OUT%\input.exe" input.cpp /link /OPT:REF || goto :failure
cl %FLAGS% /DWIN32_LEAN_AND_MEAN /Fo:"%OUT%\actors.obj" /Fe:"%OUT%\actors.exe" actors.cpp || goto :failure
cl %FLAGS% /Fo:"%OUT%\probe.obj" /Fe:"%OUT%\probe.exe" probe.cpp || goto :failure
pushd "%OUT%" || goto :failure
.\probe.exe
set "RESULT=%errorlevel%"
for %%f in (input.log actors.log worker.log) do if exist %%f type %%f
popd
popd
exit /b %RESULT%
:missing
echo MSVC C++ x86 Build Tools and Windows SDK required.
:failure
popd
exit /b 1
