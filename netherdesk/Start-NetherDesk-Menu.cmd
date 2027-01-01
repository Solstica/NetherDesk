@echo off
powershell.exe -NoProfile -File "%~dp0Start-NetherDesk.ps1" -Menu
if errorlevel 1 pause
