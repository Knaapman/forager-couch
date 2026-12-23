@echo off
setlocal
pushd "%~dp0" || exit /b 1
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto :missing
set "VSPATH="
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%i"
if not defined VSPATH goto :missing
call "%VSPATH%\VC\Auxiliary\Build\vcvars32.bat" >nul || goto :missing
set "OUT=%TEMP%\ForagerCouchMotion-%RANDOM%-%RANDOM%"
mkdir "%OUT%" || goto :failure
cl /nologo /W4 /WX /EHsc /std:c++17 /O2 /I"..\..\..\native\src" /Fo:"%OUT%\motion.obj" /Fe:"%OUT%\motion.exe" motion.cpp
if errorlevel 1 goto :cleanup
"%OUT%\motion.exe"
:cleanup
set "RESULT=%errorlevel%"
if exist "%OUT%\motion.obj" del "%OUT%\motion.obj"
if exist "%OUT%\motion.exe" del "%OUT%\motion.exe"
rmdir "%OUT%"
popd
exit /b %RESULT%
:missing
echo MSVC C++ x86 Build Tools and Windows SDK required.
:failure
popd
exit /b 1
