@echo off
setlocal
set "SCRIPT=%~dp0Start-techDE-Preview.ps1"

where.exe pwsh.exe >nul 2>&1
if not errorlevel 1 (
    pwsh.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT%"
) else (
    powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT%"
)

if errorlevel 1 (
    echo.
    echo techDE Preview failed to start. See the error above.
    pause
)
