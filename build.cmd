@echo off
rem Build sh3.exe from source: see docs\BUILDING.md (all arguments go to build.ps1).
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1" %*
exit /b %ERRORLEVEL%
