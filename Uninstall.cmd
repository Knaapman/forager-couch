@echo off
setlocal EnableExtensions DisableDelayedExpansion
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -File "%~dp0Deploy.ps1" -Uninstall
if errorlevel 1 (
    pause
    exit /b 1
)
"%SystemRoot%\System32\timeout.exe" /t 5 >nul 2>nul
exit /b 0
