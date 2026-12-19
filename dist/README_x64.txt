Silent Hunter III, x64 build (stage 3c) - installing and first runs
===================================================================

This folder holds the 64-bit build: sh3.exe, the DLLs and .act plugins, communitypatches.ini,
THIRD_PARTY_NOTICES.txt and get_ffmpeg.ps1. It is a test build: use it in a COPY of your game folder.

1. Make a separate copy of your game folder for x64 (one architecture per folder). Keep your x86 or
   original folder as it is.

2. Copy everything from this folder next to the copy's sh3.exe (back up the copy's originals first).

3. In the copy, remove or rename these 32-bit files of the original game and of mods:
     d3d9.dll, d3d9.ini   (GWX's or another mod's Direct3D wrapper: a 32-bit d3d9.dll stops the x64 game
                           from starting)
     dbghelp.dll          (the game's 32-bit copy: with it there, the x64 build cannot write crash dumps)
   binkw32.dll, EaxMan.dll, msvcr71.dll, msvcp71.dll and sh3.dll are not used by the x64 build; they may stay.

4. The player's machine needs:
     - the Microsoft Visual C++ 2015-2022 Redistributable (x64)
     - d3dx9_43.dll x64 (the DirectX End-User Runtime installs it)

5. Menu movie: the menu background movie (Bink) is played with FFmpeg 9.x, which this project does not ship.
   In the copy, run once:
       powershell -ExecutionPolicy Bypass -File get_ffmpeg.ps1
   It downloads the newest FFmpeg 9.x LGPL build from FFmpeg-Builds on GitHub, checks its SHA-256 and copies
   five DLLs (avformat-63, avcodec-63, avutil-61, swscale-10, swresample-7) and FFmpeg-LICENSE.txt next to
   sh3.exe. Without them the game runs and the menu background is black.

6. Configure with communitypatches.ini, as for the x86 build (the README of the project).

What is different on x64
------------------------
- 32-bit .act plugins (from mods) cannot load into the 64-bit game; they are skipped. Mods that ship their
  own .act need the x86 build.
- VoiceCommand (speech recognition) is not available.
- Multiplayer: only with players on the same build (x64 with x64).
- Saves: the same rules as the x86 build. Whether x86 and x64 saves load in each other is not tested yet;
  keep x64 careers in the x64 copy for now.

What to try and report: docs/stability/PLAYTEST.md of the project, plus anything that differs from the x86 build
(start, menus, museum, a new mission, combat, saving and loading your own saves). If the game crashes, the
crash dump (when dbghelp.dll was removed as above) helps.
