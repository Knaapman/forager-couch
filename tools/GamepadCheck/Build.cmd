@echo off
setlocal EnableExtensions
pushd "%~dp0" || exit /b 1
set "TEMP=%CD%"
set "TMP=%CD%"
set "FX=%SystemRoot%\Microsoft.NET\Framework\v4.0.30319"
if not exist "%FX%\csc.exe" (
  echo The x86 .NET Framework 4 compiler is required.
  popd
  exit /b 1
)
"%FX%\csc.exe" /nologo /noconfig /nostdlib+ /target:winexe /platform:x86 /optimize+ /warnaserror+ /out:ControllerCheck.exe /reference:"%FX%\mscorlib.dll","%FX%\System.dll","%FX%\System.Drawing.dll","%FX%\System.Windows.Forms.dll" ControllerCheck.cs
set "status=%ERRORLEVEL%"
popd
exit /b %status%
