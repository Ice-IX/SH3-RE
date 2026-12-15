# Sound.act

**Hybrid relink, not a build from source:** the relink is the original's code and data bytes (blobs) with 187 of ~510 functions (survey count, act-plugins.md) compiled from source and spliced in (2026-11-10, cps pass); its residue (0 for CameraBehavior) says nothing about how much is reconstructed.

Steam original `E:\SH3\vanilla\steam\Sound.act` (217,088 bytes; identical to the GWX copy).
Ghidra export: `re/analysis/Sound/` (431 functions). `ss_funcs.py sound` covers the game code
(0x10001000-0x1000e804, 262 functions).

## State (2026-10-28, first pass: documented partial, no source yet)

* **Relink harness:** `python re/tools/relink.py re/layouts/sound.py` gives **3,734 differing bytes**.
  It has the same size, section table, import DLL order, imported names with hints, and export
  names and addresses as the original. It uses three blobs (`tools/cb_actblob.py`):
  * `SND_GAME`, the game objects, a command-line object. It defines `_DllMain@12` (0x10008ed0):
    Sound.cpp has its own DllMain, so the CRT's dllmain.obj and `DisableThreadLibraryCalls` are
    not linked.
  * `SND_VORBIS`, the VC6-built Ogg Vorbis/EAX library code, 0x1000e910-0x1001d560 plus `.data`
    0x1002b734-0x10032450. It is a static-library member (`cb_actblob.BlobLib`) placed after
    the round-1 import libraries, so its code follows the import thunk run 0x1000e804-0x1000e906
    as in the original. Comp.id 10/8966.
  * `SND_OGG`, libogg's `bitwise.c` (`oggpack_*`, its `mask[]` table at 0x10032450). It is
    loaded after the CRT startup members (0x1001da90).
* **No SafeSEH:** the VC6 objects carry no `@feat.00`, so link.exe builds no load config and no
  `__security_cookie`. The two library blobs use `feat=None`.
* **The third-party code is never reconstructed.** Rich has `10/8966 x21`, `11/8168`,
  `93/4035`, `96/4035` and `95/2179`: Ogg Vorbis and EAX built with VC6 and a DDK compiler. It
  stays a blob, as kernel.md does for D3DX, libjpeg and zlib.
* **Could genuine libraries replace the FITTED third-party blobs?** (2026-11-03; the user supplied
  the real d3dx9.lib for Kernel, so the same may be possible here.) The full Rich header of the
  Steam Sound.act (prodid/build x count; prodid names as usual: 10/11 = VC6 C/C++, 95/96 = VC7.1
  C/C++, 93 = import library, 1 = Import0):
  `105/2067 x2, 15/3077 x8, 95/2179 x1, 93/2067 x2, 10/8966 x21, 11/8168 x1, 93/2179 x6,
  93/4035 x2, 96/4035 x1, 93/3077 x9, 1/0 x141, 95/3077 x5, 96/3077 x18, 92/3077 x1, 90/3077 x1`.
  * **Ogg Vorbis / libogg (and probably mpglib): `10/8966 x21`**, 21 C objects of VC6 SP5
    (cl 12.00.8966), i.e. a static library Ubisoft built from source with VC6. A genuine
    replacement needs the matching libogg/libvorbis release built with VC6 SP5 (or the original
    .lib). The image carries no `Xiph.Org libVorbis` vendor string (decoder only), so the release
    has to be identified by code comparison; candidates are the 2002-2004 releases
    (libvorbis 1.0-1.0.1, libogg 1.0-1.1). Needs: VC6 SP5 and those sources, or the original lib.
  * **`11/8168 x1`**: one VC6 RTM C++ object (likely the EAX helper code).
  * **`96/4035 x1`, `93/4035 x2`**: one C++ object and two import libraries of cl/lib 13.10.4035
    (the Windows Server 2003 DDK / DirectX 9 SDK toolchain): a prebuilt static library member, most
    likely from the DirectX 9 SDK (or Creative's EAX SDK). The matching DirectX 9 SDK release (2003-2004)
    would supply it as a genuine library.
  * **`95/2179 x1`, `93/2179 x6`**: one C object and six import libraries of the Platform SDK
    (Windows Server 2003 PSDK, 13.10.2179), already used for the import libraries.
  * The **DXSDK sample wave reader** in SND_TAIL has no record of its own that is clearly
    attributable. If it was compiled with the game's 13.10.3077, it is counted in `96/3077 x18`
    (not verified). It is DirectX SDK *sample source* (CWaveFile / dsutil), so it could be rebuilt
    from the matching DXSDK's sample files rather than a library.
  * Summary: with VC6 SP5 plus the matching Ogg/Vorbis sources (or the original static lib) and the
    matching DirectX 9 SDK, the blobs could become genuine libraries; until then they stay FITTED.
* **Source:** `src/Sound/build.json` only. Flags are assumed. No game TU was reconstructed in
  this pass. The layout already splices the MATCH functions of any `src/Sound/*.cpp`
  (`GAME.splice_tus`; `CB_SPLICE=0` turns it off).
  * Best first targets: `SoundMgr` (0x10006cb0-0x10007160). Almost every member is exported
    with its decorated name (Instance, Init, Clean, Action, Message, Get/SetVolume, GetCatVolume,
    SetFade, LoadSoundData, GetStats, GetFileCache, Get/SetMute, New, IsValidType, the copy
    constructor and `operator=`). Next comes `SoundSourceCtl` (0x10007a50-0x10007fd0, also
    exported).
  * SoundList.cpp (0x100069f0): an sController holding a list of 0x14-byte entries {object,
    enabled, playing, prev, next}. Its slots 14-20 are Add, Remove, EnableAll, DisableAll, Play,
    Stop and Reset. The `New` that follows uses `SoundMgr.h`.
* **Test:** `re/tests/test_relink_sound.py`, residue-bound (RESIDUE_MAX 3734). The section
  comparison leaves out virtual sizes, because `.text` is 0x60 short (see Open).

## Second pass (2026-10-29): 3 game TUs

| TU | sh3match | notes |
|---|---|---|
| SoundMgr.cpp (SoundMgr.h) | 24/24 | the exported `SoundMgr` (sRuntimeClass "SoundMgr", 0x16675822): per type volume/fade/mute, type 255 = master; no declared destructor (the exported `??1` is the implicit one); `GetStats` clears with `memset` |
| SoundList.cpp (SoundList.h) | 17/17 | "Sound.SoundList" (0x4BADDE79) and its runtime class; `New` returns the one instance Sound.cpp defines (0x10032560) |
| SSource.cpp (SSource.h) | 27/33 | `SoundInfo`, `SoundInfoProp` (property tree, "Category" enum names), `SoundSourceCtl` (exported), `SoundDataLib::FindData`, the "SoundSource" runtime class |

* **Flags: plain `/O2 /MD /W3` (proven).** SoundList's `??_G` inlines the out-of-line
  `~SoundList` defined in the same TU; with `/Ob1` it calls `??1`. `/Op` is ruled out (it breaks
  SoundMgr and SSource). build.json also defines `PROPERTY_NOINLINE_CSTRPROP_CTOR` (the
  "SoundSource" runtime class constructor matches only with it).
* **Kernel slot 5 is `New`:** `?New@SoundMgr@@UAEPAUsRuntimeInstance@@PAPAU2@II@Z` overrides
  sRuntimeClass slot 5, which Kernel.h calls `CreateInstance` (chosen name). SoundCommon.h maps the
  name with `#define CreateInstance New` around its `#include "../Kernel/Kernel.h"`; Kernel.h is
  not edited.
* `SoundSourceCtl` derives from `sController` *and* `SoundInfo` (+0x40; the implicit
  `operator=` null-checks the base conversion); +0x2BC is the low-level `CSSource` (Sound.cpp,
  0x17C bytes; the name comes from its messages), +0x2E8 the `sHolderList` link in
  `SoundSourceCtl::sndlist`.
* **Relink:** 68 functions spliced (5,454 bytes, 225 relocations), residue still 3,734.
  `test_relink_sound.py`: MATCH_MIN 68, SPLICED_MIN 68.
* **Open in SSource.cpp:**
  * `ApplyVolume`/`Create`: cl canonicalises `m_fVolume * volume * cat * m_fFadeVol * 0.01f`
    (every operand order gives the same code); the original multiplies in source order.
  * the constructor: scheduling of the constant loads around the vptr store;
  * `IsEnded`: the original compares the two float results as integers (`cmp`/`sete`); ours does the same since audit 3 (A3-KES-03, 2026-11-27: the float compare left the length unrounded in st0, which at the game's 64-bit precision was unequal at the end of nearly every sound);
  * `Message`: one load order in the last case; `??_ESoundSourceCtl` (167 bytes, ours 177).
  * not written: `Action` (0x100084d0, 1,600 bytes), `SoundDataLib::Serialize` (0x10008bf0).
* **Next:** Sound.cpp (`CSSource`, 0x10004xxx-0x10005720; DllMain 0x10008ed0), SoundFile.cpp
  (`MemoryFileCache`), Playlist/SdPlaylist.

## Third pass (2026-11-03)

* `SoundDataLib::Serialize` (0x10008bf0) is written in SSource.cpp (EngAlloc line 650): a DIFF
  (74%). It inlines `SoundInfoProp::Load`/`Save` of the global property object at 0x1003300c
  (plain `/O2` inlines same-TU out-of-line functions, consistent with the flags). Open: the
  original keeps the `fopen` failures' `return false` at the end of the function (ours is
  duplicated inline), and its `len` is read with one word load. SoundCommon.h now includes
  `<stdio.h>`; SoundMgr, SoundList and SSource still give 24/24, 17/17, 27/34.
* Still 68 functions spliced, residue 3,734 (MATCH_MIN/SPLICED_MIN unchanged).
* **No from-source link yet:** the condition (every game TU exists) is not met. Missing:
  Sound.cpp (CSSource, the DirectSound/EAX wrappers 0x10004340-0x10005720, DllMain), SoundFile.cpp
  (the Ogg/wave/ADPCM file readers 0x100062c0-0x100069f0, calling the Vorbis library:
  ov_open_callbacks 0x1000ea10, ov_info 0x1000fc40, ov_pcm_total 0x1000f5b0), Playlist,
  SdPlaylist, SMicrophone, and the code before Playlist (0x10001000-0x10001670).
* Not written: `SoundSourceCtl::Action` (0x100084d0, 1,600 bytes).

## Fourth pass (2026-11-03): every game TU, first from-source link

TU map (link order; addresses of the original):

| TU | range | sh3match | notes |
|---|---|---|---|
| Mp3Stream.cpp (FITTED name) | 0x10001000-0x10001670 | 15/20 | the MP3 frame reader (FILE*, 32 KB buffer, frame sync, mpglib `decode_header`); first emitter of SSource.h's exported implicit members (0x100012d0-0x100015e0) and of `CSoundFile::GetDecoded/GetPlayed` |
| Playlist.cpp | 0x10001670-0x100033d0 | 9/22 | "SoundPlaylist2", `CPlaylist` (attested by its Trace); preload thread, directory scan (`data\sound\<dir>\*.*`, .mp3/.ogg/.wav) |
| SdPlaylist.cpp | 0x100033d0-0x10003eb0 | 12/17 | "SoundPlaylist", an sRenderController; its holder list is SoundMgr's `g_pPlaylists` (0x100324f4) |
| SMicrophone.cpp | 0x10003eb0-0x10004340 | 8/12 | "Receiver" (plain sRuntimeClass); the first microphone owns the listener |
| Sound.cpp | 0x10004340-0x10005720 | 13/35 | DirectSound8 device, primary buffer, `CSListener` (3D listener + EAX `IKsPropertySet`), `CSSource` |
| SoundFile.cpp | 0x10005720-0x100069f0 | 10/31 | callbacks, `MemoryFileCache` (`g_FileCache` 0x10027058, 64 entries of 0x110), `CSoundFile` readers: wave (vftable 0x1001eccc), Ogg (0x1001ece4, vorbisfile callbacks on memory files), MP3 (0x1001ed10, 0x13814 bytes) |
| SoundList.cpp, SoundMgr.cpp | (unchanged) | 17/17, 24/24 | |
| SSource.cpp | 0x10007230-0x10008ed0 | 27/35 | + `SoundSourceCtl::Action` (STUB, written at the end of the TU so the EngAlloc lines stay) and the exported statics (`sndlist`, `pData`, `szFolder`, `g_SoundInfoProp`) |
| SysMain.cpp (FITTED name) | 0x10008ed0 | 1/1 | DllMain and the module handle (0x10033014): after SSource.cpp's code *and* .bss, so its own TU (not Sound.cpp) |
| [SND_TAIL blob] | 0x10008ef0-0x1000e804 | - | third-party: the DirectX SDK sample wave reader (mmio) and mpglib (C linkage, `__cdecl`) |

* **Totals:** 136 MATCH (MATCH_MIN 136), 136 spliced (SPLICED_MIN 136), hybrid residue still
  3,734. Many functions are STUBs or DIFFs written from Ghidra's output in this breadth-first pass.
* **build.json:** `/I E:\tools\dxsdk_2003\Include` (dsound.h for Sound.cpp and SoundFile.cpp;
  Sound.cpp includes `<initguid.h>` so the IIDs are its own selectany data). SoundCommon.h keeps its
  local `IDirectSoundBuffer` only when dsound.h is not included.
* **`__LINE__` layout:** EngAlloc lines are pinned with `//@L<n>` markers and
  `re/tools/snd3_pad.py`, which inserts blank lines or, where the code above is longer than the
  original's, a `#line` directive marked `// LAYOUT (snd3_pad)` (a layout directive, not original
  source; rerun the tool after edits).
* **.bss order:** the plain globals of Sound.cpp, SdPlaylist.cpp, SMicrophone.cpp, SoundFile.cpp
  and SysMain.cpp have explicit `= 0` initialisers, so cl puts them in definition order
  (cl-data-order.md). SSource.cpp's class object is `g_SourceClass` (FITTED: with
  `g_SoundSourceClass` cl placed `g_SoundInfoProp` first).
* **Tools:** `re/tools/snd3_dis.py` (annotated disassembly of any range, with exports, imports,
  strings and pool constants), `re/tools/snd3_pad.py`.

### From-source link (`layouts/sound_src.py`, `tests/test_relink_sound_src.py`)

* Objects in link order: the 10 game TUs, `Placeholder.cpp` (FITTED: one unreferenced function
  calling GetModuleHandleA, LoadLibraryA, GetProcAddress, strlen, strcmp, mmioWrite and
  mmioCreateChunk, exports Sound.act does not import; /OPT:REF drops it but Rich Import0 counts
  them: 141 as in the original), then two FITTED blobs of original bytes:
  * `SND_TAIL`: .text 0x10008ef0-0x1000e804, .rdata 0x1001f1a0-0x10024848, .data
    0x1002b460-0x1002b734, .bss 0x10033018-0x100462ac (bounds from the relocations: nothing else
    refers into them). Entry points named for the game TUs (FITTED, C linkage): `WaveOpenFile`,
    `WaveStartDataRead`, `WaveReadFile`, `WaveCloseReadFile`, `decode_header`, `InitMP3`, `ExitMP3`.
  * `SND_POOL`: the merged constant pool 0x100248f8-0x10024a38, which the library blobs refer to.
* Libraries as in the hybrid; `SND_VORBIS` and `SND_OGG` are the same library blobs, `SND_VORBIS`
  also defining `ov_clear`, `ov_open_callbacks`, `ov_pcm_total`, `ov_raw_seek`, `ov_info` and
  `ov_read` (0x1000e910, 0x1000ea10, 0x1000f5b0, 0x1000f620, 0x1000fc40, 0x1000fc80; the first
  three of sound.md's third pass, the others FITTED). Never reconstructed.
* Result: links; 208,896 bytes against 217,088 (STUB code is shorter, everything after .text
  moves); **residue 179,852 bytes** (RESIDUE_MAX 190,000 with the size difference). Same section
  names; same import DLL order and every import name with its hint except MSVCR71 `_purecall`
  (the abstract `CSoundFile` vftable, whose pure slots call it, is not emitted yet); Rich Import0
  141; the export module name and all 72 export names in order. The Rich object counts differ (each
  blob stands for several objects).
* `test_byte_identical` is an expected failure.

### Open (fourth pass)

* The DIFF/STUB functions above, notably `CSSource`'s constructor (0x10005130), `Rewind`
  (0x10004730), `SoundSystemInit`, the MP3 reader (`CMp3File` Decode/Read/SetBuffer), the Ogg
  `Open`/`Read`/`Decode`, `MemoryFileCache::Load`, `CPlaylist::Message`/`LoadDirectory`/`Prepare`,
  `SoundSourceCtl::Action` (1,600 bytes).
* The abstract `CSoundFile` base vftable (0x1001ecb4) and the ICF-folded `??_G`s that set it.
* SSource.cpp's DIFFs (constructor, Create, ApplyVolume, IsEnded, Message, `??_E`) and Serialize:
  not attempted in this pass.

## scs pass (2026-11-04): CSSource, the file readers, SoundSourceCtl::Action

From-source link (`layouts/sound_src.py`): 208,896 -> **217,088** bytes (the original size), `.text`
0x1ac2b -> **0x1cf3b** (original 0x1cffb: 0xc0 short), `.data` exact (0x1f2c4), every import with its
hint (MSVCR71 `_purecall` came with the abstract `CSoundFile` vftable), residue 179,853 -> **148,997**
(`test_relink_sound_src.py`: RESIDUE_MAX 150,000, `IMPORTS_MISSING` empty, new `test_same_size`).
Hybrid: **152** MATCH, 152 spliced (MATCH_MIN = SPLICED_MIN = 152), residue 3,734 unchanged.
`tools/literal_scan.py sound`: 0 suspects.  New tools (`scs_*`): `scs_stat.py` (from-source section
sizes, missing imports, residue; `--layout` for a scratch layout copy), `scs_missing.py` (annotated
functions the from-source link drops), `scs_m.py` (sh3match of a scratch TU with
SH3MATCH_REPORT_DIR), `scs_count.py` (MATCH counts per TU from re/progress).

| TU | before -> after | written |
|---|---|---|
| Sound.cpp | 13/35 -> 15/35 | `CSSource` constructor 0x10005130 (1006/977 bytes: the reader by extension, the whole file or a 2-second streaming buffer, the equalizer check, `CreateBuffer`, the shared-source holder, `Rewind`/`Clear`), `Rewind` 0x10004730 (559/563: the streaming half-buffer refill), `CreateBuffer` (EAX 2.0 support query), `GetPlayPos`, `Restart`, `Play`, the `CSListener` constructor (95%), `SoundSystemInit`; `InitBufferDesc` takes (desc, bytes, flags, format, GUID) |
| SoundFile.cpp | 10/31 -> 23/31 | `CWaveFile` Open/Close/Read, `COggFile` Decode/Read (MATCH) and Open (697/700), `CMp3File` FreeBuffers/SetBuffer/Decode/constructor (MATCH), Read (574/576), Open; `MemoryFileCache::Load(file, load, own)` (360, also the unload) and `Get` (slot 2, was "Remove"); the class declarations moved to the new `SoundFile.h` (FITTED name) |
| SSource.cpp | 27/35 (unchanged) | `SoundSourceCtl::Action` 0x100084d0 (1594/1587: the library lookup and creation, the nearest microphone, distance cut-off, 3D position and Doppler velocity, the start with random pitch, the half-buffer refill) |
| Mp3Stream.cpp | 15/20 | `#include "SSource.h"` moved after the frame reader: its exported implicit members are now emitted after the reader's code, as in the original |

Findings:
* **The readers were dropped by /OPT:REF** before this pass (6,192 bytes of written functions, listed by
  `scs_missing.py`): only the `CSSource` constructor references them.
* **mpglib is C++ (thiscall):** `InitMP3`/`ExitMP3`/`DecodeMP3` take the decoder in ecx.  The
  layout's `SND_TAIL` names are now `?InitMP3@mpstr@@QAEXXZ`, `?ExitMP3@mpstr@@QAEXXZ` and
  `?DecodeMP3@mpstr@@QAEHPAEHPAMHPAH@Z` (0x1000a150, new); `SND_POOL` defines `_GUID_NULL` (0x10024a24,
  the dxguid constant merged into the pool).
* `CSoundFile` has an inline constructor (`m_bOpen`, `m_nSize`, the WAVEFORMATEX, the counters): the
  three reader constructors start with it before their vptr store.
* The Ogg reader keeps the memory file in place (`MemoryData` at +0x304, not a pointer); a cached file
  the cache owns is taken over (`Load(file, false, false)` inlined).  The callbacks are a `.data`
  struct (0x10027048, the 16 bytes `.data` was short).
* `RandRange` (Playlist), `MulTransform` (SMicrophone) and `Clamp` (Sound) are no longer `static`:
  SSource's Action calls them across TUs.  SSource.cpp includes `SMicrophone.h` before Action (after
  the `__LINE__`-pinned code).
* Open: the object order inside Mp3Stream/SoundFile (the from-source residue is positional), the DIFFs
  above, `PrepareSound`'s second argument (PrepareThread pushes 1; settled by audit 3, A3-KES-01: it is stored at the sound's +0x2b0, CSSource's prefill flag), Playlist's `Message`/`LoadDirectory`/
  `Prepare` (DIFFs of the right size).

## Layout

| range | contents |
|---|---|
| 0x10001000-0x1000e804 | game TUs: Playlist (0x10001670...), SdPlaylist (0x100033d0), [SMicrophone], Sound (0x10005130, DllMain 0x10008ed0), SoundFile (0x100063f0), SoundList (0x100069f0), SSource (0x10007410...), ... |
| 0x1000e804-0x1000e906 | import thunks of the first search round (Kernel, property, DSOUND, ...) |
| 0x1000e910-0x1001d560 | Vorbis/EAX library code (VC6) |
| 0x1001d560-0x1001da90 | Utils thunks, then the CRT with the library's MSVCR71 thunks interleaved |
| 0x1001da90-0x1001de20 | libogg bitwise.c |
| 0x1001de20-0x1001df60 / -0x1001dffb | `.text$yc` / `.text$yd` |
| .rdata 0x1001e240-0x10024a38 | game `.rdata` and the shared constant pool (0x100248f8.., referenced by game and library) |
| .data 0x10027004-0x10027028 | `.CRT$XCU` (9) |
| .data | game `.data` 0x10027040-0x1002b734, Vorbis `.data` -0x10032450, ogg `.data` -0x100324d8; `.bss`: game -0x100462ac, Vorbis 4 bytes, CRT |

* Library order: Kernel, dsound (DirectX SDK 2003), WinMM, property, kernel32, User32, Ole32
  (PSDK 2003), [Vorbis], Utils, msvcrt, [ogg], oldnames. This gives the import descriptor order.
* Rich Import0 is 141 against 134 imports. The 7 phantoms come from `tools/cb_phsearch.py`'s best
  (not exact) split, with FITTED names: 3 KERNEL32, 2 MSVCR71, 2 WINMM. `.reloc` needs 211
  discarded relocations (FITTED count).

## Open

* **CRT member order:** the original loads the `memmove` thunk (0x1001d56c) before atonexit.
  The memmove reference comes from the Vorbis member, whose symbols enter the search list after
  the game's. The harness therefore places the CRT 0x60 bytes short and shifts the ogg and
  `.text$yc` code.
* **IAT order:** the exact phantom split and the MSVCR71 order the Vorbis member induces.
* All game TUs exist (fourth pass); most of their functions are DIFFs or STUBs.

## Fitted, not recovered

* Harness only:
  * the 7 phantom import names and their positions;
  * the 211 relocations;
  * the transplanted Rich header.
* From-source link only: `Placeholder.cpp` (the phantom callers); the `SND_TAIL` and `SND_POOL`
  blobs (original bytes) and their section bounds; the names given to the blobs' entry points
  (`WaveOpenFile`... `ExitMP3`, `ov_clear`, `ov_raw_seek`, `ov_read`).
* scs pass: `SoundFile.h` (name and the move of the reader classes), `MemoryData`, `s_OggCallbacks`,
  `mpstr`'s method names and the C++ blob symbols, `MemoryFileCache::Get`, every `CSSource`/reader
  member name added (`m_nHalf`, `m_nFill`, `m_nCurHalf`, `m_nRate`, `m_nBase`, `m_nPlayPos`, `m_nEq`,
  `m_nFx`, `m_b158`, `m_pBufs`...), the `#include` placement in Mp3Stream.cpp and SSource.cpp, the
  `#line` directives written by snd3_pad.py for the new EngAlloc lines.
* Fourth pass source: the TU names `Mp3Stream.cpp` and `SysMain.cpp`; every class and member name
  not attested (`CPlaylistClass`, `PlaylistFile`, `SdPlaylist`, `SdPlaylistClass`, `SMicrophone`,
  `ReceiverClass`, `CSListener`, `CSoundFile`, `CWaveFile`, `COggFile`, `CMp3File`, `Mp3Stream`,
  `MemoryFile`, `IEaxManager`, `ISoundCallback`, the `g_*`/`s_*` globals, `g_SourceClass`); the
  `#line` directives written by snd3_pad.py; `SoundSourceCtl::Action`'s position at the end of
  SSource.cpp; the explicit `= 0` initialisers (chosen for the .bss order).
* Source (all names not attested unless exported): `SoundMgrCtl`, `SoundListClass`,
  `SoundSourceClass`, `SoundListEntry`, `CSSource` method names, `GetTargetName`,
  `g_SoundList`, `g_pPlaylists`, `g_FileCache`, `g_bSoundOK`, the `SoundSystem*` functions,
  every member name except the property names, `g_SoundInfoProp` (0x1003300c, declared extern
  in SSource.cpp); the `CreateInstance` -> `New` macro and the local
  `IDirectSoundBuffer` declaration in SoundCommon.h (workarounds).

## literal_scan pass (2026-11-04)

`tools/literal_scan.py sound`: 2 -> **0** suspects. Playlist's RandRange is the usual
`(float)((hi - lo) * (Random32() * 2.3283064365386963e-10) + lo)`: now **MATCH** (Playlist 10/22, MATCH_MIN
137). Hybrid residue 3,734 unchanged; from-source 179,852 -> 179,853 (positional).

## gap2 annotations (2026-11-04)

`tools/gap2_unannot.py`; 15 exact matches annotated (end of each TU), all MATCH: Playlist's
`CPlaylistClass::IsKindOf`/`New`, `CPlaylist::IsKindOf`/`Clone`, `??_GPlaylistFile`, `??_ESoundInfoProp`
0x10001ee0, the `??_G` 0x100023c0 (ICF survivor of SoundInfoProp/CPlaylist/SdPlaylist/CSSource/CSListener,
annotated in Playlist, whose range holds it), its `$E3`; `sHolderList`'s constructor 0x100033a0 in
SdPlaylist (the first copy in link order); the `$E` initializers / atexit thunks of SMicrophone, Sound
(0x1001df90), SoundFile (0x1001deb0, 0x1001dfa0), SoundList and SSource.  Not annotated: the
`return 1` `New` copies 0x10004300/0x10008ee0 (folded, two addresses).  Hybrid: **167** spliced
(`MATCH_MIN` = `SPLICED_MIN` = 167), residue 3,733 (3,734); from-source link unchanged.

## scs2 pass (2026-11-09)

From-source link: `.text` 0x1cf3b -> **0x1cfcb** (original 0x1cffb), residue 148,997 -> **146,577**
(`test_relink_sound_src.py` RESIDUE_MAX 148,000).  The residue is positional: after SetVolume/SetPitch alone
it measured 67,109 (the later TUs happened to sit at the original's 16-byte phase); the GetPlaySize and
SetEnvironment fixes move the Sound TU by 29 bytes and it went back up.  This was error cancellation, not a real
alignment: Mp3Stream, Playlist and SdPlaylist are 33/25/26 bytes too long, and the then-short GetPlaySize
(-22) and SetEnvironment (-9) offset part of it, so later objects landed at the original addresses by
chance.  The correct GetPlaySize (MATCH) and SetEnvironment put SSource at -0x10 (`shiftprof.py`).
The real fix is the earlier TUs' size gaps (their DIFFs), not keeping the wrong bodies.  Hybrid: **170** MATCH, 170 spliced,
residue 3,733 (MATCH_MIN = SPLICED_MIN = 170).  `literal_scan.py sound`: 0 suspects.
`cbp_order.py sound`: out of order 27 -> 26 (SMicrophone 4 -> 3).  No shared engine header was edited.

* Sound.cpp: `CSSource::SetVolume` (MATCH: the volume clamped to 0..100, `f = v * 0.01f` in its own
  statement, then `f * 9400 - 10000`; in one expression cl folds 0.01 * 9400), `SetPitch` (MATCH: the rate
  times the pitch, rounded; `if (f < 100) f = 100; else if (f > 200000) ...`), `GetPlaySize` (MATCH: the
  branches were inverted and the stream size is unsigned), `CSListener::SetEnvironment` (DIFF, 7 bytes: the
  environment id is written into the `name` argument's slot, and the function returns 0 after "EAX: applied";
  the failed-apply path returns the negative result: a real wrong return, found by retscan).
* SMicrophone.cpp: the constructor is defined first (its EngAlloc is on line 40 without a `#line`),
  `GetRuntimeClass` is in-class (`(sRuntimeClass *)&g_ReceiverClass` through a forward declaration), so the
  in-class virtuals come first in the object as in the original; `TransformPoint` is not static (the original
  calls it from MulTransform) and computes x, y, z before the stores (MATCH).  Open: the constructor and the
  two `??_G` are placed early/late (the original defers the constructor), and MulTransform keeps an argument
  in edx where the original uses ebx (cl knows the same-TU callee keeps edx; `__declspec(noinline)` does not
  change it).
* retscan: `SoundSourceCtl::IsEnded` ([0,1] vs [1]: the original compares the floats as integers, code
  shape) and `CSSource::CreateBuffer` ([0,1] vs []: the original returns computed values) are noise.  The
  other first-scan hits are fixed (SetEnvironment) or binding artifacts (`~CMp3File` at 0x10006320 is
  OggRead's address: OggRead, 109 of 114 bytes, stays unbound because the unannotated `~CMp3File` takes the
  annotation; `Mp3Stream::Init`).
* Fitted, not recovered: the forward declaration of `g_ReceiverClass` in SMicrophone.h; the local names of
  the new bodies.

## scs3 pass (2026-11-10): the size gaps of Mp3Stream, SdPlaylist and Playlist

From-source link: residue 146,577 -> **146,662** (+85, positional; RESIDUE_MAX 148,000 kept), `.text` 0x1cfcb ->
**0x1cfeb** (original 0x1cffb).  Mp3Stream and SdPlaylist now have the original sizes (they were 33 and 26 bytes
long); Playlist is 32 bytes long by its 16-byte slots (LoadDirectory +21 -> one slot, PrepareSound +3 -> one slot),
so Sound.obj starts at +0x20 (was -0x20).  Hybrid: **182** MATCH, 182 spliced (17,139 bytes, 643 relocations),
residue 3,733 unchanged (MATCH_MIN = SPLICED_MIN = 182).  `literal_scan.py sound`: 0 suspects.  `retscan.py sound`:
the two known noise hits (IsEnded, CreateBuffer).  No shared engine header was edited.

| TU | function | result |
|---|---|---|
| Mp3Stream | NextFrame 0x100011d0 | MATCH (286 -> 251): `m_nPos + n > m_nLen` comparisons and a top-tested frame loop (`next: for (;;) { ... m_nPos++; goto next; }`, codegen-recipes item 6; cl rotated the plain `for (;;)` and duplicated the Sync call) |
| Mp3Stream | 0x10001170 | MATCH: it is the **constructor** `Mp3Stream::Mp3Stream()` (returns this), not an `Init`; CMp3File's constructor runs it as the member initialisation (still MATCH) |
| SdPlaylist | Select 0x10003e10 | MATCH (192 -> 148): `RandInt` is defined after Select (cdecl, not inlined; Select is emitted last as in the original); RandInt MATCH with `(Random32() * (1.0 / 4294967296.0)) * n` |
| SdPlaylist | Message, Enable, Action | Message and Enable MATCH: `m_ppSounds[m_nCurrent]` is indexed again for the call (`if (m_ppSounds[cur]) m_ppSounds[cur]->SetVolume(v)`: the register shuffle of the original), Message is a `switch`; Action 681 -> 689 (= original, one register choice left): the same re-indexing, the library entry tested as `if (data) {...} else Trace`, `!(dt <= 0)` |
| Playlist | Message 0x10002970 | MATCH: a wrong case constant (**0x66FC3929**, not 0x66FC3927: the switch subtracts 6, 2, 0x66FC3921); `m_nCurrent` read into a local per case; case 5 tests `!(m_fTime < m_fDelay)` (the compare was inverted); case 6/8 handle the not-loaded path first |
| Playlist | WaitLoaded, IsLoaded | WaitLoaded MATCH (the `-1` slot waits first); IsLoaded at the original size (164; `pos / total >= 0.93 || pos >= 1.95`, early returns), DIFF in block order |
| Playlist | Update 0x100032c0 (was STUB) | MATCH: a sound without a CSSource counts as ended (`if (s->m_pSound && ...) return;`, the null test was on the wrong side); `PlayNext(m_ppSounds[cur]->GetPlaySize() - m_ppSounds[cur]->GetPlayPos())` |
| Playlist | Setup 0x100031b0 (was STUB) | MATCH: `!m_nFiles ? 0 : Random32() * 251 % m_nFiles` |
| Playlist | PrepareSound / PrepareThread | `PrepareSound(int i, int prefill)` takes a second argument (`ret 8`; Prepare passes 0 and 1, the thread 1). It is not unread, as this row first said: the original stores it at the sound's +0x2b0 (0x10001bf7 `mov eax,[esp+0x18]` / 0x10001c07 `mov [esi+0x2b0],eax`), CSSource's prefill flag for files longer than 16 s; ours stored the track index there until audit 3 (A3-KES-01, 2026-11-27): PrepareThread MATCH; PrepareSound 418 of 415 (register choice: the original keeps the library entry in ebp and reloads `i`) |
| SMicrophone | MulTransform 0x10003f90 | MATCH (item 20): `TransformPoint` declared `inline` (FITTED; cl does not inline it, but no longer keeps MulTransform's argument in edx across the call); TransformPoint still MATCH |

Not changed: the constructor deferral of SMicrophone (moving the constructor after MulTransform puts the in-class
virtuals after it too; the original emits them before TransformPoint), LoadDirectory (820 of 799: the original
caches `_stricmp` in edi and keeps 0 in ebp; ours caches EngFree), the remaining DIFFs of Sound, SoundFile, SSource.

Fitted, not recovered (scs3 pass): the `inline` on TransformPoint, the `cur` locals of CPlaylist::Message, the
position of RandInt after Select (attested only by the emission order), every new local name; PrepareSound's second
parameter name (`prefill` since audit 3, A3-KES-01: it is read, and stored as the sound's prefill flag; it was `threaded`, "never read").

## rb pass (2026-11-10): LoadDirectory, SetRange, x87

From-source link: residue 146,662 -> **147,879**, positional (RESIDUE_MAX 148,000 kept). `.text` is 0x1cfeb -> 0x1cfcb
(original 0x1cffb). Playlist is now 16 bytes long instead of 32, so Sound.obj starts at -0x20 instead of +0x20
(`shiftprof.py`). The earlier number came from the scs2 pass's error cancellation: Playlist's excess offset the
short later TUs. Hybrid: **183** MATCH, 183 spliced, residue 3,733 (MATCH_MIN = SPLICED_MIN = 183).
`literal_scan.py sound`: 0 suspects. `retscan.py sound`: the two known noise hits.

| TU | function | result |
|---|---|---|
| Playlist | LoadDirectory 0x10002e90 | DIFF, **799 of 799** (was 820), sim 23% -> 96%. `PlaylistFile *first = 0, *last = 0;` is declared together at the top; `last` used to be declared after the `_findfirst` test. With the late definition, cl caches `EngFree` in ebx for the whole function. With it at the top, 0 is in ebx at entry, `this` is in ebx for the final loop and `strncat` is not cached, as in the original. Left: in the extension loop the original has `_stricmp` in edi and 0 in ebp, ours the reverse; the final loop's `i * 0x100` and `f` swap with it. |
| Playlist | PrepareSound 0x10001ae0 | not changed (418 of 415). The original has `i` in ebx and `data` in ebp, and reloads `i`. A fail path `m_ppSounds[i] = s`, `data` declared at the top, a conditional initialiser, and an inline release helper (the original's `mov eax, ecx` before the DeleteMe vtable load) all give the same code. |
| Sound | CSSource::SetRange 0x100046d0 | **MATCH** (logic): `if (lo >= hi \|\| lo < 0 \|\| hi < 0 \|\| !m_p3D) return;`. The compare forms (`test ah,1 / je`, `test ah,5 / jnp`) are those of the inverted tests, so NaN ranges reach the calls; `lo < hi && lo >= 0 && ...` rejected them. |
| SMicrophone | Action 0x100040e0 | not changed (381 of 387). The velocity block has item 32's shape in the original: `v[0]`, `v[1]` stored, `z` kept, `k = 10 / dt` popped. `double k` gives the `fstp st(0)` and diff-ins 38 -> 29, but ours keeps `v[0]` in a register where the original stores it and reloads it, and the size moves to 379. |
| SSource | SoundSourceCtl::Action | its x87 blocks are the original's (offsets only); the difference is upstream (0 cached in esi for a store the original writes as an immediate). |

Fitted, not recovered (rb pass): the placement of `last`'s declaration (C style, beside `first`).

## cps pass (2026-11-10): static functions, Play, SMicrophone::Action

From-source link: residue 147,879 -> **146,913** (RESIDUE_MAX 148,000 -> 147,000).  Hybrid: **187** MATCH, 187 spliced,
residue 3,733 (MATCH_MIN = SPLICED_MIN = 187).  `literal_scan.py sound` 0; `retscan.py sound`: the two known noise hits;
`gap2_unannot.py`: only the known folded `New` copies.  No shared header used by Sound was changed.

| TU | function | result |
|---|---|---|
| Sound | InitBufferDesc 0x10004350, SafeRelease 0x10004a30 | **MATCH**: both were `static`.  cl 13.10 gives a `static` function whose address is not taken a register convention (the first argument in a register, fewer pushes at the call sites; codegen-recipes item 33): ours were 88 and 19 bytes against 92 and 25, and every caller was off.  Without `static` the original's cdecl code; SafeRelease is then inlined everywhere except CreateBuffer, as in the original (one call at 0x10004cd1) |
| Sound | SoundSystemInit 0x10004a80 | **MATCH** (was STUB): it only differed in those calls; annotation now FUNCTION |
| Sound | CSSource::Play 0x10004fa0 | **MATCH** (117 -> 125): `bool looping = loop \|\| !m_bStreamed;` and `Play(0, 0, looping ? DSBPLAY_LOOPING : 0)` (the original converts the bool with `test cl,cl / setne bl`) |
| SMicrophone | Action 0x100040e0 | DIFF, 379 of 387 (ratio 0.71 -> 0.76, diff-ins 38 -> 28): `double k = 10.0f / dt` and `for (i < 3) v[i] *= k` (item 32 and the rb pass's loop rule: v[1] stored and reloaded, v[2] forwarded, k popped).  Left: the original also stores and reloads `v[0]` (8 bytes); helpers with pointer parameters, a subtraction helper and statement orders give the same code |
| Playlist | PrepareSound 0x10001ae0 | not changed (418 of 415).  `m_ppSounds[i]->DeleteMe()` (re-indexed) gives the original's `mov eax, ecx` but makes the function 430 bytes: `data` stays in memory.  A calibration (+1 reference to `data`) gives `data` ebp and 414 bytes, so the original has one more `data` reference or one `i` reference fewer (the original reloads `i` from its slot after the strcpy, and its fail path stores `s`, not 0); not found |
| Playlist | LoadDirectory | not changed (799 of 799; register choice) |
| SSource | `??_ESoundSourceCtl` 0x10008e20 | not changed (177 of 167): ours keeps the flag in bl and CSEs 0 in ebp; plain `delete m_pHolder; delete m_pSound;` (the null tests are the compiler's) gives the same code.  The annotation binds to `??_ESSourceData` (131 bytes) by similarity |

* GetPlayPos (170 of 156): the original cross-jumps the non-streamed return into the final conversion of
  `m_nBytesPerSec`; no source form tried gives the merge with the original's unsigned conversion of `pos`.
* Fitted, not recovered (cps pass): the loop form of SMicrophone::Action's velocity scale (marked `// FITTED (cps)`).
## psw3 pass (2026-11-10, stopped early: priority moved to sh3.exe)

From-source link: residue 146,913 -> **145,205** (RESIDUE_MAX 147,000 -> 146,000; positional; `.text` still 0x1cfcb of
0x1cffb).  Hybrid: **188** MATCH, 188 spliced (MATCH_MIN = SPLICED_MIN = 188).  No shared header was changed.

| TU | function | result |
|---|---|---|
| Mp3Stream (SSource.h) | `~SSourceData` 0x10001570 | **MATCH**.  The original is a bare `jmp [__imp_??1sAutoList]` (6 bytes).  The user-written `virtual ~SSourceData() {}` stored the vptr first (12 bytes), and sh3match bound the annotation to `??3` by similarity.  The implicit destructor does not store the vptr, so SSource.h now declares no destructor (a comment keeps the line).  `??_G`/`??_ESSourceData` are 6/12 bytes shorter too. |

Found, **not applied** (wound down before the change and its test run):
* **CSSource::Set3D 0x100050f0, a likely logic fix.**  The original indexes `mov edx,[edx*4+0x10027040]`, a `.data`
  table (not `const`, not `.rdata`) that holds `{2, 0}`: mode 0 -> `DS3DMODE_DISABLE`, mode 1 -> `DS3DMODE_NORMAL`.
  Sound.cpp has `static const DWORD s_3DModes[2] = { DS3DMODE_NORMAL, DS3DMODE_HEADRELATIVE }` (values and section
  both wrong; sh3match's reloc error points at .rdata 0x100248b8 against 0x10027040).  The fix to try is
  `static DWORD s_3DModes[2] = { DS3DMODE_DISABLE, DS3DMODE_NORMAL };`.  Before keeping it, check the .data order of
  Sound.cpp (0x10027040 is the first game `.data` object).
* SetEaxProps 0x10004430: the code is identical.  The reloc error is the content check of the EAX 2.0 listener GUID
  at .rdata 0x100248a8 (`{0306A6A8-B224-11d2-99E5-0000E8D8C722}`, the same value as ours).  Ours lands in another .rdata
  section, so this is data placement in the merged pool, not code.

## P11 (2026-11-24): built from source

Details in [docs/dll-rebuild/P11.md](../../docs/dll-rebuild/P11.md).

* **The functional build is from source alone:** `build_dll.py sound`, check_dll PASS. It is made of the game TUs, the
  new `Wave.c` (the sample wave reader, 4/4 MATCH), the new `mpglib\` (Ubisoft's C++ mpglib port, rebuilt; LAME 3.96.1's
  LGPL tables / DCTs are included from the third-party folder at build time, not kept in the repository:
  `mpglib\LICENSE-NOTES.md`), and **libvorbis 1.0 + libogg 1.0** compiled from
  the verified release archives (`re/tools/third_party.py`, `re/tools/data/third_party.json`, recipe tokens
  `tp:sound_vorbis` / `tp:sound_ogg`). There is no EAX library: `g_pEaxManager` is never set.
* The psw3 lead on Set3D was applied: the table is `{DS3DMODE_DISABLE, DS3DMODE_NORMAL}` in .data, and Set3D is MATCH.
* CSSource::Stop calls SoundList::Reset (0x10006b70), not Pause. It now MATCHes for real; before, sh3match had bound
  the wrong external.
* The SMicrophone.h EngAlloc line is 47 again. Playlist.cpp annotates SSourceData's vector deleting destructor
  (0x10001f50), so SSource.cpp's 0x10008e20 binds SoundSourceCtl's.
* Annotations: 264, of which 214 MATCH; the remaining 50 are FUNC-EQ (re/tools/data/func_eq/sound.json).
* The hybrid relink (re/layouts/sound.py) and the byte-level from-source layout (sound_src.py) are unchanged and
  still use their blobs. Their tests pass.
