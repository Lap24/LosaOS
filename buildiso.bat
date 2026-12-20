@echo off
rem Losa OS ISO builder - thin wrapper around buildiso.ps1 (no WSL needed). All arguments are passed on.
rem   buildiso.bat            build dist\LosaOS-dev.iso
rem   buildiso.bat -Run       build and start QEMU
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0buildiso.ps1" %*
if errorlevel 1 (
  echo.
  echo Build failed - see the messages above.
  pause
  exit /b 1
)
pause
