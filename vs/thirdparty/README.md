# Third-party inputs of the VS2022 x86 build (stage 3a)

What the VS2022 build needs from outside the repository, and how each part is produced. Results of the WP1
probes: `docs/modernization/STAGE3A_WORKPLAN.md`, section 2.

| Input | Used by | VS2022 build | Setup |
|---|---|---|---|
| D3DX9, June 2010 SDK (`d3dx9.h` ..., `d3dx9.lib` = import library of `d3dx9_43.dll`) | Kernel | include path `<tools>\dxsdk_jun10\Include` **after** the Windows SDK (so `d3d9.h` is the Windows SDK's); link `<tools>\dxsdk_jun10\Lib\x86\d3dx9.lib` | `vs\setup\dxsdk_jun10.py --exe DXSDK_Jun10.exe [--tools DIR]`: carves the two cabinets out of the exe (never run), `expand -F:` the 14 files, SHA-256 checked |
| libogg 1.3.6, libvorbis 1.3.7 + vorbisfile (BSD) | Sound.act | static `sound_ogg.lib`, `sound_vorbis.lib` | `vs\thirdparty\build_third_party.py --out DIR [--search DIR] [--download] [--if-stale]` (build_vs.cmd runs it whenever Sound is built) |
| dr_mp3 0.7.4 (`dr_mp3.h`, MIT-0) | Sound.act (`DrMp3.cpp`, `Mp3Stream.h`) | include path `<third-party root>\dr_mp3-0.7.4\dr_mp3` (build.json `tp:dr_mp3-0.7.4/dr_mp3`) | extracted and verified by the same script (step 1) |
| RAD binkw32.dll import library | movietex.act | link `binkw32.lib` | `vs\thirdparty\binkw32\make_binkw32_lib.py --out DIR\binkw32.lib` |
| musl 1.2.6's libm (25 files of `src\math\`, `src\internal\libm.h`; MIT) | every image (our math library, STAGE3_PLAN 3b) | static `sh3libm.lib`: the project `vs\thirdparty\musl\sh3libm.vcxproj` in sh3.sln | `re\tools\third_party.py extract` (build_vs.cmd's setup step, when `<third_party>\musl-1.2.6` is missing) |
| ATL 14 (`atlbase.h`, `atlstr.h`, `atlcoll.h`, `atls.lib`) | sh3.exe (comms page), Intro.dll | VS2022's `atlmfc\include` / `atlmfc\lib\x86` (auto-linked `atls.lib`) | VS component `Microsoft.VisualStudio.Component.VC.ATL` |
| Windows SDK libraries (d3d9, dsound, strmiids, vfw32, ws2_32, wsock32, wininet, shlwapi, winmm, version, advapi32, ole32, uuid, user32, gdi32, shell32) | all images | Windows SDK 10.0.26100.0 `um\x86` | VS component `Microsoft.VisualStudio.Component.Windows11SDK.26100` |

## libogg / libvorbis / dr_mp3

`re\tools\third_party.py` and `re\tools\data\third_party.json` stay the one description: each release archive
(name, URL, size, SHA-256; dr_mp3 is a single file pinned to a dr_libs commit, `"type": "file"`), the SHA-256 of
every source and header file used, and the libraries (sources, includes, defines, flags). Nothing of the packages
is in the repository. The user's decisions of 2026-12-17 replaced 1.4b's libogg 1.0 / libvorbis 1.0 by 1.3.6 /
1.3.7 and its mpglib port (LAME-derived, LGPL) by dr_mp3; the 1.0 releases stay in the manifest as test-only
references (`ref_ogg10`, `ref_vorbis10`) of `src\tests\Sound\run_ogg_compare.py`, which this script does not build.

`build_third_party.py` does three things:

1. `third_party.extract` of the packages Sound.act needs (libogg 1.3.6, libvorbis 1.3.7, dr_mp3 0.7.4). The root
   (`--root`, else `%SH3_THIRD_PARTY%`, else `<repo>\third_party`) gets the verified trees. Trees that already
   verify are left alone. A missing tree is extracted from `<root>\_downloads`, or from an archive found below a
   `--search` folder by size and SHA-256 (on the project machine: `E:\tools\third_party\_downloads`); with
   `--download` a still missing archive is fetched from the manifest URL and checked (size and SHA-256) before use.
   It does not run any configure script or makefile.
2. VS2022 `cl` compiles each (non-test) manifest library with the manifest's flags and defines (`/nologo /c /O2 /MD
   /W2`, `WIN32 NDEBUG _MBCS _LIB _WIN32`) plus the image float model `/arch:SSE2 /fp:precise`, with
   `vs\shared\sh3_math.h` (our math library) and, for libvorbis, `vorbis\vorbis_ftoi_sse2.h` forced in: libvorbis'
   `lib\os.h` rounds float to int with x87 assembly on `_M_IX86`; the forced header includes os.h once as if for x64,
   so its SSE2 `vorbis_ftoi` (`_mm_cvtsd_si32`) is used. VS2022 `lib` then archives them: `sound_vorbis.lib`
   (libvorbis 1.3.7's `lib\*.c` of its CMake source list without the encoder `vorbisenc.c`, plus `vorbisfile.c`)
   and `sound_ogg.lib` (`framing.c`, `bitwise.c`). Sound.act links them where the recipe does: `sound_vorbis` after
   Ole32, `sound_ogg` before Uuid.
3. A stamp (`third_party.stamp`: the toolset, SDK, flags and manifest of the build); `--if-stale` skips steps 1-2
   when the stamp and the libraries are current and the sources still verify.

## binkw32

`binkw32\binkw32.def` lists the 9 functions movietex.cpp calls (`_BinkOpen@8` ... `_BinkCopyToBuffer@28`). These
are binkw32.dll's export names with the `__stdcall` decoration. `lib /def:` cannot make an import library for
them, because VS2022's lib turns `BinkOpen@8` into the import name `BinkOpen@8` (name type NO_PREFIX).
`make_binkw32_lib.py` therefore generates one `__declspec(dllexport) __stdcall` stub per def entry, compiles it,
and runs `lib /def /name:binkw32.dll stubs.obj`. That gives name type NAME and the import name `_BinkOpen@8`,
the same as RAD's library. Two options check the result: `--dll <game>\binkw32.dll` (every name is exported) and
`--check-image <game>\movietex.act` (every import of the original is in the def).

## musl (sh3libm, our math library)

`musl\sh3libm.vcxproj` builds `sh3libm.lib` from musl 1.2.6's double functions `sin`, `cos`, `tan`, `asin`,
`acos`, `atan`, `atan2`, `exp`, `log`, `log10`, `pow` and what they need (25 files of `src\math\` and
`src\internal\libm.h`). The manifest (`re\tools\data\third_party.json`, package `musl-1.2.6`) holds the archive's
URL, size and SHA-256 and the SHA-256 of each file used; nothing of musl is in the repository. musl is MIT; the
fdlibm-derived files keep Sun's permissive notice, exp / log / pow carry Arm's MIT notice.

* The sources are compiled unchanged. `include\` gives them what musl's own build would: `features.h` (no symbol
  visibility, no weak aliases), `endian.h` (little-endian), an empty `fp_arch.h`, and `musl_names.h` (forced into
  every file), which reads the UCRT's `<math.h>` first and then renames musl's public functions to `musl_sin` ...,
  so that they never meet the UCRT's declarations of the same names.
* Always `/arch:SSE2 /fp:precise /Gv`, whatever the images use: on x86 a `__cdecl` function returns through the
  x87 register, and MSVC then did the last operation of some functions on the x87 unit (a float result rounded
  twice, 1 ulp off the x64 result); `__vectorcall` returns in xmm0. Over 36 million inputs per architecture the
  x86 SSE2 and x64 builds gave the same bits (`re\experiments\libm`, not tracked: the harness and its results).
* `lm_api.c` holds the entry points: `lm_sin` ... `__cdecl`, each only passing on musl's result, so the game's
  x87 code (stage 3a) and later SSE2 / x64 code all get the same bits. The float functions (`lm_sinf` ...) are the
  double function rounded to float, as the x86 UCRT's own inline `sinf` is: correctly rounded except on rare hard
  inputs (musl's own float functions are only faithful: up to 19% of `acosf` results 1 ulp off).
* `..\shared\sh3_math.h`, forced into every TU of the images, sends the game's calls there; `..\check_math.py`
  checks a build's images; `re\tests\test_libm.py` checks the pieces and the library's results.
* `build_sh3libm.py` builds the same library outside MSBuild (the project's source list, its flags written out)
  for the native test suites' `--vs2022` runs.
