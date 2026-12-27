@echo off
setlocal EnableExtensions DisableDelayedExpansion
rem Compile only the in-memory fake-device tests. Do not define COUCH_INPUT_TEST
rem (the game lab's file-driven input) or NDEBUG (which disables assertions).
set "CL="
set "_CL_="
set "LINK="
set "_LINK_="
for %%i in ("%~dp0..\..\..\native") do set "NATIVE=%%~fi"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto :missing
set "VSPATH="
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%i"
if not defined VSPATH goto :missing
call "%VSPATH%\VC\Auxiliary\Build\vcvars32.bat" >nul || goto :missing
if not defined TEMP exit /b 1
set "OUT=%TEMP%\ForagerCouchInputTest-%RANDOM%-%RANDOM%"
mkdir "%OUT%" || exit /b 1
pushd "%OUT%" || exit /b 1
cl /nologo /W4 /EHsc /std:c++17 /MT /DWIN32_LEAN_AND_MEAN /DCOUCH_INPUT_SELFTEST /I"%NATIVE%\third_party\minhook\include" /Fo:input.obj /Fe:input.exe "%NATIVE%\src\couch_input.cpp"
if not "%errorlevel%"=="0" goto :failure
.\input.exe
if not "%errorlevel%"=="0" goto :failure
cl /nologo /W4 /EHsc /std:c++17 /MT /DWIN32_LEAN_AND_MEAN /DCOUCH_INPUT_SELFTEST /DCOUCH_FOUR /I"%~dp0." /I"%NATIVE%\third_party\minhook\include" /Fo:four.obj /Fe:four.exe "%NATIVE%\src\couch_input.cpp"
if not "%errorlevel%"=="0" goto :failure
.\four.exe
if not "%errorlevel%"=="0" goto :failure
cl /nologo /W4 /EHsc /std:c++17 /MT /DWIN32_LEAN_AND_MEAN /DCOUCH_FOUR /I"%NATIVE%\third_party\minhook\include" /Fo:startup.obj /Fe:startup.exe "%~dp0startup.cpp"
if not "%errorlevel%"=="0" goto :failure
.\startup.exe
if not "%errorlevel%"=="0" goto :failure
echo Offline simulation only. No physical controllers, Steam, or Forager involved.
del /q input.obj input.exe four.obj four.exe startup.obj startup.exe
popd
rmdir "%OUT%"
exit /b 0
:missing
echo MSVC C++ x86 Build Tools and Windows SDK required.
exit /b 1
:failure
echo Test failed. Build output retained in "%OUT%".
popd
exit /b 1
