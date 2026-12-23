@echo off
setlocal
if /i "%~1"=="--check" (
  powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Tools\Launch.ps1" -Check
) else if "%~1"=="" (
  powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Tools\Launch.ps1"
) else (
  powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Tools\Launch.ps1" -Import "%~f1"
)
if errorlevel 1 (
  if /i not "%~1"=="--check" pause
  exit /b 1
)
exit /b 0
