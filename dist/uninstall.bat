@echo off
rem ASCII only: cmd cuts UTF-8 text in batch files at random places. Everything is in patch\setup.ps1.
if not exist "%~dp0patch\setup.ps1" (
  echo Please extract the whole zip first, then run uninstall.bat again.
  pause
  exit /b 1
)
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0patch\setup.ps1" -Remove
pause
