@echo off
rem Build with Visual Studio 2022 through sh3.sln (stage 3a): see docs\BUILDING.md "Visual Studio 2022 build" (all arguments go to build_vs.ps1).
rem The VC7.1 build stays build.cmd.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build_vs.ps1" %*
exit /b %ERRORLEVEL%
