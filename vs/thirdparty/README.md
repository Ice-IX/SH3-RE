# Third-party inputs of the VS2022 x86 build (stage 3a)

What the VS2022 build needs from outside the repository, and how each part is produced. Results of the WP1
probes: `docs/modernization/STAGE3A_WORKPLAN.md`, section 2.

| Input | Used by | VS2022 build | Setup |
|---|---|---|---|
| D3DX9, June 2010 SDK (`d3dx9.h` ..., `d3dx9.lib` = import library of `d3dx9_43.dll`) | Kernel | include path `<tools>\dxsdk_jun10\Include` **after** the Windows SDK (so `d3d9.h` is the Windows SDK's); link `<tools>\dxsdk_jun10\Lib\x86\d3dx9.lib` | `vs\setup\dxsdk_jun10.py --exe DXSDK_Jun10.exe [--tools DIR]`: carves the two cabinets out of the exe (never run), `expand -F:` the 14 files, SHA-256 checked |
| libogg 1.0, libvorbis 1.0 + vorbisfile | Sound.act | static `sound_ogg.lib`, `sound_vorbis.lib` | `vs\thirdparty\build_third_party.py --out DIR [--search DIR]` |
| LAME 3.96.1 mpglib excerpts (tables, DCTs; LGPL) | Sound.act (`mpglib\*.cpp` include them) | include path `<third-party root>\lame-3.96.1\derived` (build.json `tp:lame-3.96.1/derived`) | written and verified by the same script (step 1) |
| RAD binkw32.dll import library | movietex.act | link `binkw32.lib` | `vs\thirdparty\binkw32\make_binkw32_lib.py --out DIR\binkw32.lib` |
| ATL 14 (`atlbase.h`, `atlstr.h`, `atlcoll.h`, `atls.lib`) | sh3.exe (comms page), Intro.dll | VS2022's `atlmfc\include` / `atlmfc\lib\x86` (auto-linked `atls.lib`) | VS component `Microsoft.VisualStudio.Component.VC.ATL` |
| Windows SDK libraries (d3d9, dsound, strmiids, vfw32, ws2_32, wsock32, wininet, shlwapi, winmm, version, advapi32, ole32, uuid, user32, gdi32, shell32) | all images | Windows SDK 10.0.26100.0 `um\x86` | VS component `Microsoft.VisualStudio.Component.Windows11SDK.26100` |

## libogg / libvorbis / LAME

`re\tools\third_party.py` and `re\tools\data\third_party.json` stay the one description: each release archive
(name, URL, size, SHA-256), the SHA-256 of every source and header file, the derived LAME excerpts (line ranges
plus their SHA-256), and the two libraries (sources, includes, defines, flags). Nothing of the packages is in the
repository.

`build_third_party.py` does two things:

1. `third_party.extract`. The root (`--root`, else `%SH3_THIRD_PARTY%`, else `<repo>\third_party`) gets the
   verified trees. Trees that already verify are left alone. A missing tree is extracted from
   `<root>\_downloads`, or from an archive found below a `--search` folder by size and SHA-256 (on the project
   machine: `E:\tools\third_party\_downloads`). The script never downloads. It does not run any configure script
   or makefile.
2. VS2022 `cl` compiles each manifest library with the manifest's flags and defines (`/nologo /c /O2 /MD /W2`,
   `WIN32 NDEBUG _MBCS _LIB _WIN32`) plus the 3a float model `/arch:IA32 /fp:precise /Qfast_transcendentals`.
   VS2022 `lib` then archives it. The output is `sound_vorbis.lib` (libvorbis 1.0 `lib\*.c` as in
   `win32\vorbis_static.dsp`, plus `vorbisfile.c`) and `sound_ogg.lib` (`framing.c`, `bitwise.c`). Sound.act links
   them where the recipe does: `sound_vorbis` after Ole32, `sound_ogg` before Uuid.

A WP2 project can call the script as a pre-build step, or carry the same lists as two static-library
`.vcxproj` files. Either way the manifest is the source of the file lists and flags.

## binkw32

`binkw32\binkw32.def` lists the 9 functions movietex.cpp calls (`_BinkOpen@8` ... `_BinkCopyToBuffer@28`). These
are binkw32.dll's export names with the `__stdcall` decoration. `lib /def:` cannot make an import library for
them, because VS2022's lib turns `BinkOpen@8` into the import name `BinkOpen@8` (name type NO_PREFIX).
`make_binkw32_lib.py` therefore generates one `__declspec(dllexport) __stdcall` stub per def entry, compiles it,
and runs `lib /def /name:binkw32.dll stubs.obj`. That gives name type NAME and the import name `_BinkOpen@8`,
the same as RAD's library. Two options check the result: `--dll <game>\binkw32.dll` (every name is exported) and
`--check-image <game>\movietex.act` (every import of the original is in the def).
