@echo off
rem Builds cmdr_userfolder.c into a relocatable image; make_blob.py moves its code to 0x004E9000, the
rem virtual address of the section the patcher adds to SH3Cmdr.exe (after .rsrc, which ends at 0xE8200).
rem Usage: build_blob.cmd [TOOLS]   (TOOLS defaults to %SH3_TOOLS%, else <repo>\tools: vc71 and psdk2003)
setlocal
set TOOLS=%~1
if "%TOOLS%"=="" set TOOLS=%SH3_TOOLS%
if "%TOOLS%"=="" set TOOLS=%~dp0..\..\..\tools
set PATH=%TOOLS%\vc71\bin;%PATH%
set INCLUDE=%TOOLS%\vc71\include;%TOOLS%\psdk2003\common\include
cd /d "%~dp0"
if not exist out mkdir out
cl /nologo /c /O1 /Oy /W3 /Zl /Foout\cmdr_userfolder.obj cmdr_userfolder.c || exit /b 1
link /nologo /NODEFAULTLIB /FIXED:NO /BASE:0x10000000 /ENTRY:CmdrUserFolder@8 /SUBSYSTEM:WINDOWS ^
  /MERGE:.rdata=.text /MERGE:.data=.text /OUT:out\cmdr_userfolder.exe out\cmdr_userfolder.obj || exit /b 1
