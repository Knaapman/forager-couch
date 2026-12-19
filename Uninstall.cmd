@echo off
powershell.exe -NoProfile -File "%~dp0Deploy.ps1" -Uninstall
if errorlevel 1 (
    pause
    exit /b 1
)
exit /b 0

