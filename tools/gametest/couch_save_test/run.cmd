@echo off
setlocal
pushd "%~dp0" || exit /b 1
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto :missing
set "VSPATH="
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%i"
if not defined VSPATH goto :missing
call "%VSPATH%\VC\Auxiliary\Build\vcvars32.bat" >nul || goto :missing
set "OUT=build-%RANDOM%-%RANDOM%"
mkdir "%OUT%" || goto :failure
set "SRC=..\..\..\native\src"
set "MODE="
if /i "%~1"=="party" set "MODE=/DCOUCH_FOUR"
if /i "%~1"=="probe" set "MODE=/DCOUCH_ACCOUNT_PROBE"
cl /nologo /W4 /EHsc /std:c++17 /DWIN32_LEAN_AND_MEAN %MODE% /I"%SRC%" /Fo%OUT%\ /Fe:%OUT%\test.exe test.cpp "%SRC%\files.cpp" "%SRC%\couch_backup.cpp"
if not "%errorlevel%"=="0" goto :failure
"%OUT%\test.exe"
if not "%errorlevel%"=="0" goto :failure
for %%f in (test.exe test.obj files.obj couch_backup.obj) do del "%OUT%\%%f"
rmdir "%OUT%"
popd
exit /b 0
:missing
echo MSVC C++ x86 Build Tools and Windows SDK required.
:failure
popd
exit /b 1
