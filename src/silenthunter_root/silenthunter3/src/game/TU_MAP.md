# game library (link piece A): translation units, 0x4d68f0-0x50ecb4

Source directory: `silenthunter3/src/game/`. The `__FILE__` string
`e:\ubi_projects\silenthunter_root\silenthunter3\src\game\GameInfoSensor.h` puts the project
here. `.cpp` strings are relative (`.\gameinfo.cpp`), so `source_prefix` is `.\`.

Reconnaissance tools: `re/archive/tools/game_tu.py <a.asm> funcs|vtables|strings|rrefs|drefs|xcu|eh` and
`re/archive/tools/game_xref.py`. `a.asm` is the output of `sh3commands_dis.py 4d68f0 50ecb4`.

## Build flags (`build.json`): `/nologo /c /O2 /Ob1 /MD /W3`, no `/GS`, no `/EHsc`

* **No /GS.** The piece contains no call to `__security_check_cookie` (0x51a03b) and no read of
  the cookie (0x543b00), although dozens of frames hold char arrays (sprintf buffers, for
  example 0x4e42f0 with 0x420 bytes).
* **No /EHsc.**
  * Functions with local objects that have destructors have no `fs:[0]` frame. Examples:
    `CIniFile` in 0x4dbae0, 0x4e4940, 0x503ce0, 0x5068c0, 0x50b2b0 and 0x50d420;
    `sCamera` in 0x5004d0 (DrawRank); `sStdNameFinder` in 0x4db080.
  * The only EH frames are 0x50bb10, 0x50bbc0, 0x50cf80 and 0x50d030 in the std::map TU. Each
    is an STL `_TRY_BEGIN / _CATCH_ALL ... throw;` (`_Buynode`). The FuncInfo has 1 try block,
    a catch(...) handler and no unwind actions.
  * cl emits such frames without /EHsc (warning C4530). This was verified with a micro-compile:
    without /EHsc, try/catch gets a frame and a local object with a dtor does not; with /EHsc
    both get one. The same TU (0x50d420) also has a frameless local `CIniFile`, so it is not
    /EHsc either.
  * The .xdata$x of A (0x5339d8-0x533bf4) holds 6 FuncInfos. Two (0x533aac and 0x533afc) are
    orphans of ICF-folded `_Buynode` copies. It also holds the throw info for `std::out_of_range`
    ("invalid map/set<T> iterator"); its copy ctor is ICF/COMDAT-shared with G at 0x480ff0.
* **/Ob1.** Trivial non-inline functions are called rather than inlined from later functions
  of the same TU:
  * gameinfo: 0x4e1cd0 (8 instructions) is called from 0x4fa9f0, and 0x4efd20 from 0x4fa5c0.
  * Sensor TU: 0x500ec0 is called from 0x500f00.
  * A micro-compile of the 0x4e1cd0 pattern inlines it under plain `/O2` and keeps the call
    under `/O2 /Ob1`.
  * Larger callees, such as a switch, strcat intrinsics or varargs, are not auto-inlined even
    by plain `/O2`. Do not use them as evidence.
  * Every TU looks the same, so one build.json serves the whole project. If a TU ever shows
    auto-inlining of a non-inline function, give it a subdirectory `build.json` (sh3match uses
    the nearest one). `source_prefix` + the path relative to that directory must then still
    give `.\X.cpp`, so a subdirectory build.json needs `"source_prefix": ".\\"` with the TU
    directly in it. Changing the cwd would also change header `__FILE__`s: avoid that unless
    it is required.
* **Matched flag probes** (`E:/SH3/re/experiments/gamelib/ob1/*.cpp`, moved out of src, compiled with `/O2 /Ob1`): 0x4e1a70,
  0x4e1ac0, 0x4d6a30, 0x4d76d0, 0x4d7c50, 0x50d990 and 0x50de30 all **MATCH**. Move these
  functions into their real TUs (`gameinfo.cpp`, the scene TU and `font.cpp`) (the probes stay
  in E:/SH3/re/experiments/gamelib/, not counted as progress). Their names and member layouts are guesses.
* **CRT old names.** The original link includes OLDNAMES.lib, and the code calls MSVCR71 by
  its old POSIX names. Use `stricmp`, `strcmpi`, `getcwd`, `chdir`, `cprintf` (and possibly
  `itoa`, `mkdir`, `strlwr`, `strnicmp`, `strdup`), not the underscore names. See
  `re/archive/docs/sh3exe-link.md`.

## Partition corrections (layouts/sh3exe_partition.json is slightly off for A)

* `.text$yc`: A starts at **0x51b6e0**, not 0x51b990.
  * 0x51b6e0-0x51b93f: gameinfo's 18 `CIniFile` globals.
  * 0x51b940 and 0x51b970: the Sensor TU's `GameInfoTorpedo` runtime class and creator.
* `.CRT$XCU`: A starts at **0x53b1fc**.
* `.text$yd`: A starts at **0x51cce0**.
* `.data`: A starts at **0x541c70** (`TObjectCreator<GameInfoTorpedo>` instance).

## TU table

Function counts take the union of the CC-padding split and Ghidra (16-aligned starts), so
they are approximate. "EH" means C++ EH frames.

| # | TU (file) | Code | Funcs / bytes | Key classes / vtables | .rdata | .data / .bss | Dyn. init (XCU / yc / yd) | EH | Name evidence and notes |
|---|---|---|---|---|---|---|---|---|---|
| 1 | `scene.cpp` (**guess**) | 0x4d68f0-0x4db64f | 49 / 19.8 KB | vtables 0x52d608, 0x52d634 (sRefTarget-derived, ??_G 0x4d68f0, ctor 0x4d6930), 0x52d660 (sController-derived; slots 13/14 are Water's 0x5016f0/0x501720), 0x52d6a0 (rank-decoration sRuntimeInstance; Message = ConfigureMan 0x500be0), 0x52d700/0x52d988 (sObject-derived), 0x52d830, 0x52dde8 (sSector-derived, ??_G 0x4dab80); cEngAnswer-derived loader (0x4d76d0) | 0x52d5f8-0x52dea7 | none | none | no | Scene/world loader: data/scene.dat/.sim/.dsd, IntroCam, animation library, controllers/materials/textures, SH3ColManager, render loop 0x4d90f0 (DrawMuseum). Calls gameinfo, Water, SunHalo, terrain, Env. Calls piece C at 0x4db5c7. Holds the pooled literal "GameInfoMonitoringSensors". |
| 2 | `gameinfo.cpp` | 0x4db650-0x50039f | 134 / 150.9 KB | CGameInfo (huge object, +0x1fea6c...; dtor 0x4e4460, ??_G 0x4f0230, adjustors 0x4e45b0/c0/d0; vtables 0x52ee04/0x52ed98/0x52ed84/0x52ed78), CMessage-derived message (0x52ed64/0x52ecf8, ??_G 0x4e4280), 0x52eda0 (CMessage-derived; 0x4fb440 10.6 KB handler), sAutoList element 0x52dea8 (600 x 0xbd8), 0x52debc (6 save files) | 0x52dea8-0x52fd93 | .bss 0x5fd920-0x5fefb3 (18 `CIniFile` globals at 0x5fd928 + n*0x130, ...); many externs in G's .bss (0x5f5f60-0x5fd918) | XCU 0x53b1fc-0x53b244 (18), yc 0x51b6e0-0x51b93f, yd 0x51cce0-0x51ce0f | no | `.\gameinfo.cpp` (30 EngAlloc sites). Career, patrol, crew, renown, medals, NavalAcademy, crew heads/helmets, Museum, message cfgs, campaign/save files. No sign of a split (no forward calls from 0x4db650-0x4e46b0 into the rest; literals monotonic; the CIniFile globals are shared by both halves). Contains several 1.5-10 KB functions (0x4dbfa0, 0x4e4940, 0x4e8e90, 0x4eb490, 0x4f0c60 (32 KB, includes 0x4f3a60), 0x4fb440). |
| 3 | `ConfigureMan.cpp` | 0x5003a0-0x500bff | 6 / 2.1 KB | rank-texture manager; 0x500be0 = Message slot of scene's vtable 0x52d6a0 (out-of-line here) | 0x52fd94-0x52fe1f | .bss 0x5fefb4-0x5fefbb | none | no | `.\ConfigureMan.cpp` (EngAlloc lines 0x60, 0x68). Ranks.ini, "RANK %d", local sCamera. |
| 4 | `GameInfoSensor.cpp` (**guess**; includes `GameInfoSensor.h` as a sibling, giving the absolute lower-case __FILE__) | 0x500c00-0x5016ef | 36 / 2.8 KB | CGameInfoTorpedo (sController + CMessage; vtables 0x52ff00/0x52feec/0x52fe80, ctors 0x501200/0x501250, dtor 0x5012a0), GameInfoMonitoringSensors controller (0x52ff38), sRuntimeClass-derived 0x52fe20/0x52fe44, `MsgNet::TObjectCreator<..>` (0x52ff70, Create 0x501620 = IMessageNet.h line 285) | 0x52fe20-0x52ffe7 | .data 0x541c70; .bss 0x5fefbc-0x5feff3 | XCU 0x53b248-0x53b250, yc 0x51b940-0x51b9bf, yd 0x51ce10-0x51ce3f | no | `GameInfoSensor.h` EngAlloc lines 0x40 (0x501650) etc.; "GameInfoTorpedo", "sGameInfoTorpedo". sh3commands (piece B) creates GameInfoTorpedo. |
| 5 | `WaterObject.cpp` | 0x5016f0-0x5037ef | 25 / 8.4 KB | water object (vtables 0x530748, 0x5307b0 ??_G 0x5037d0 / dtor 0x503370, 0x5307f8), 0x530744 (1 slot -> Sea's 0x504890); controller methods 0x5016f0/0x501720 for scene's 0x52d660 | 0x52ffe8-0x53087b (VS/PS shader texts first) | .data 0x541c74-0x541ca7; .bss 0x5feff4-0x5ff11f (sPixelShaders, sMaterial 0x5ff070) | XCU 0x53b254/0x53b258, yc 0x51b9c0-0x51ba3f, yd 0x51ce60-0x51ce8f | no | `.\WaterObject.cpp`. WaterProgram, WaterEnvironment, WaterBumpMap, Water/FoamPixelShader. |
| 6 | `SunHalo.cpp` | 0x5037f0-0x5047ff | 12 / 4.1 KB | CSunHalo (0x53087c, ??_G 0x503920); post effects (effects.cfg: glare, blur, droplets, diffraction) | 0x53087c-0x5309cb | .data 0x541ca8; .bss 0x5ff120-0x5ff17b | XCU 0x53b25c (DiffractionShader), 0x53b260 (0x5ff15c ctor 0x504030), yc 0x51ba40-0x51ba8f, yd 0x51ce90 | no | `.\SunHalo.cpp` (0x5037f0). It may be two TUs (SunHalo + effects from 0x503ce0); nothing decides this. |
| 7 | `Sea.cpp` / FFT waves (**guess**; three objects since fableL7: `Sea.cpp` 0x504720-0x5050af the waves, `SeaFoam.cpp` 0x5050b0-0x50570f with its plain constants 0x5309fc and the table 0x62b588, `SeaFFT.cpp` 0x505710-0x50604f with the 16-aligned buffers 0x62f590 and `.data` 0x541cb0; the rest of this row describes all three) | 0x504800-0x50604f | 15 / 6.2 KB | wave/FFT tables; function-pointer table 0x541cb0 switched to SSE versions (0x505cf0/0x505db0/0x505e70) after `cpuid` in 0x505f60 (inline __asm) | 0x5309cc-0x530a47 | .data 0x541cac-0x541cdf; .bss 0x5ff17c-0x62fc93 (big arrays) | XCU 0x53b264 (`g_62fc90 = InitFFT()`, 0x505f60) | no | SeaFoam%02i.tga, Peak.tga. Called from WaterObject. |
| 8 | `TerrainMaps.cpp` (**guess**) | 0x506050-0x506e3f | 12 / 3.6 KB | map tile reader (ctor 0x506050 used via vector-ctor iterator) | 0x530a48-0x530abf | .bss 0x62fc94-0x62fcb7 | none | no | "RLE compression on terrain maps not implemented!", TerrainMaps, MapsNo, Tiles, Format, fopen. The call 0x506330 -> 0x507ea0 is cross-TU. |
| 9 | `TerUtils.cpp` | 0x506e40-0x5081af | 18 / 5.0 KB | 0x530ef8 (sAutoList-derived, ctor 0x5073f0, ??_G 0x507a80), 0x530f0c (3 slots) | 0x530ac0-0x53117e (0x400-byte table at 0x530ac0) | .bss 0x62fcb8-0x62fdb7 | none | no | `.\TerUtils.cpp` (8 EngAlloc sites). Tile names N%03d/S/E/W, height-data decompression, tile load errors. |
| 10 | `Terrain.cpp` (**guess**) | 0x5081b0-0x50ad9f | 32 / 11.2 KB | terrain object (0x531908 ??_G 0x509670; 0x531968 ??_G 0x5096c0), forests, locations placement, mines/anti-sub nets | 0x531180-0x531abf (shader texts first; XCU names at the end) | .data 0x541ce0-0x541d23 (0x541cec-0x541d08 also used by Env 0x50b2b0); .bss 0x62fdb8-0x630687 | XCU 0x53b268-0x53b270 (TerrainProgram/Shader/ReflectionShader), yc 0x51baa0-0x51bb5f, yd 0x51cea0-0x51cecf | no | TVector.h EngAlloc (0x508f30). Calls the std::map TU heavily. |
| 11 | `Env.cpp` (**guess**) | 0x50ada0-0x50b65f | 9 / 2.2 KB | 0x531bac (1 slot, dtor 0x50afd0) | 0x531ac0-0x531d2b | .bss 0x630688-0x6307b7 (`CIniFile` "Data/Env/Env.cfg") | XCU 0x53b274, yc 0x51bb60, yd 0x51ced0 | no | Sea types, EnvColors, SkyColors, TerrainTypes.raw, Terrain.cfg, TVector.h. Possibly 2 TUs (TerrainTypes from 0x50afd0). |
| 12 | `Locations.cpp` (**guess**) | 0x50b660-0x50d7df | 40 / 8.6 KB | 0x531d2c (??_G 0x50b660 + ICF 0x481010); std::map / _Tree instantiations; std::string (msvcp71) | 0x531d2c-0x531e53 | .data 0x541d24-0x541d47 (`std::out_of_range` TypeDescriptor) | none | **yes** (STL try/catch only, no /EHsc) | Data/Terrain/Locations.cfg, MaxObjSlope...; SimExternalData.h inline (0x50d420) and TVector.h (0x50d770). Template code: order and ICF are irregular. **fableL11: two objects.** `MineFields.cpp` (**name guessed**; CNetItem / CMineItem / CMineFields / CNets, 0x50b660-0x50cd3f, 27/27) and `Locations.cpp` (CLocationObj / CLocations, 0x50cd40-0x50d7df, 17/17): sh3.exe has the shape "in-place functions, the trees' template members, end phase" twice (re/archive/docs/cl-emission-order.md, fableL11). |
| 13 | `font.cpp` | 0x50d7e0-0x50ecb3 | 20 / 5.3 KB | CFontBase (0x531e60, slot 1 = `_purecall`, dtor 0x50d990, ??_G 0x50ddb0), CFont (0x531e74, ??_G 0x50de30), 0x531e5c (??_G 0x50dd90) | 0x531e54-0x531e93 | none | none | no | `.\font.cpp` (3 EngAlloc sites). Markup parser 0x50d7e0 (backtick codes `C0x..` colour, `T..`). |

### ICF-folded and shared code referenced from A's vtables
* 0x52dea8 holds 0x4b7940 and 0x456ee0 (G).
* 0x52ed78 holds 0x516bd0 (B, sh3commands). 0x52eda0 holds 0x412d80 (G).
* 0x52fe24 holds 0x513a60 (B). 0x52ff70 holds 0x4c4d80 (G, Mission).
* 0x531d2c holds 0x481010 (G).
* 0x52ed84 uses 0x4e1a10 twice.
* The out_of_range copy ctor is at 0x480ff0 (G).
* Write these functions normally in the TU. sh3match cannot bind a copy that was folded
  elsewhere, so give it no annotation, or annotate the surviving address only in the TU that
  owns it.
* Some virtuals of classes constructed in an earlier TU are emitted out of line in a later one.
  Examples: scene's 0x52d660 slots → Water (0x5016f0/0x501720), scene's 0x52d6a0 slot 3 →
  ConfigureMan (0x500be0), Water's 0x530744 → Sea (0x504890). The vtable itself is emitted by
  the first TU that needs it. The class is therefore declared in a shared game header with
  out-of-line virtuals.

## Engine headers per TU (see ../ENGINE_HEADERS.md)

| TU | Headers |
|---|---|
| scene | Kernel.h (heavy: sObject/sSector/sController/sRefTarget/cEngAnswer/sStdNameFinder), Utils.h (WriteLog x70+), FileManager.h, IMessageNet.h, SimData.h; kernel32/advapi32 |
| gameinfo | FileManager.h (CIniFile: 326 calls), Kernel.h, SimData.h, IMessageNet.h, Utils.h; user32/kernel32; CRT stdio/string |
| ConfigureMan | Kernel.h (sCamera, sMaterial, sTexture), FileManager.h (CIniFile, LoadTgaTexture) |
| GameInfoSensor | Kernel.h (sController, sRuntimeClass), IMessageNet.h (CMessage, SIDNet, TObjectCreator line 285) |
| WaterObject | Kernel.h only (sObject, sVertexProgram, sPixelShader, sMaterial, sController) |
| SunHalo | Kernel.h, FileManager.h |
| Sea | Kernel.h, FileManager.h; inline __asm (cpuid, SSE) |
| TerrainMaps | Kernel.h, FileManager.h, CRT stdio (fopen/fread) |
| TerUtils | Kernel.h, FileManager.h, CRT |
| Terrain | Kernel.h, Utils.h, FileManager.h, TVector.h |
| Env | FileManager.h, Kernel.h, TVector.h |
| Locations | Kernel.h, FileManager.h, Utils.h, TVector.h, SimData.h (SimExternalData.h inline, not written yet), `<map>` and `<string>` (msvcp71) |
| font | Kernel.h, FileManager.h |

Shared game headers still need to be written. Candidates: `gameinfo.h` (CGameInfo, used by
scene, the Sensor TU and sh3commands), `GameInfoSensor.h`, `WaterObject.h`, `SunHalo.h`,
`TerUtils.h`/terrain headers and `font.h`.

## Unit-test candidates (self-contained logic)
* **TerUtils.cpp**:
  * tile naming N/S/E/W%03d (0x507350);
  * lat/long-to-tile helpers;
  * height-data decompression (0x507ac0 area, 0x400-byte table at 0x530ac0).
* **Sea TU**: FFT table init 0x505f60 (bit reversal + cos/sin twiddles; pure function) and the
  scalar/SSE butterfly kernels 0x505710/0x5059b0/0x505c50 against 0x505cf0/0x505db0/0x505e70.
  The two sets must agree with each other.
* **font.cpp**: the markup parser 0x50d7e0 and the visible-length counter 0x50d960 (skips
  backtick sequences). Both are pure string logic.
* **TerrainMaps**: tile index/offset arithmetic (0x506080, 0x506290).
* **gameinfo**: small pure helpers. Examples: 0x4e1a70 (rank to texture id), date and renown
  arithmetic.

## Proposed work packages (5 parallel agents)

| WP | TUs | ~funcs | ~bytes |
|---|---|---|---|
| 1 | gameinfo.cpp, first half 0x4db650-0x4e8e8f (one file, shared with WP2: split by address ranges, coordinate through STUB annotations) | 90 | 55.4 KB (many small) |
| 2 | gameinfo.cpp, second half 0x4e8e90-0x50039f (contains the 10 KB functions) | 44 | 95.5 KB (few huge) |
| 3 | scene.cpp + ConfigureMan.cpp + GameInfoSensor.cpp | 91 | 24.7 KB |
| 4 | WaterObject.cpp + SunHalo.cpp + Sea.cpp + font.cpp | 72 | 24.1 KB |
| 5 | TerrainMaps + TerUtils + Terrain + Env + Locations | 111 | 30.6 KB |

* gameinfo is a single 151 KB TU. Two agents editing one file conflict, so the alternative is
  one gameinfo agent and one agent for WP3. In that case WP3 also writes the shared
  `gameinfo.h` early, because scene, the Sensor TU and sh3commands use CGameInfo fields.
* WP1 should own `gameinfo.h`, and WP2 should send its layout additions through WP1.
* WP3 owns the scene TU, which constructs classes declared by WP4 (water controller, SunHalo)
  and by WP5 (terrain). WP4 and WP5 should publish those class headers first.

## Status (sh3match.py, after the third pass)

| TU | match | notes |
|----|-------|-------|
| scene.cpp | 43/47 | pass 11: LoadScene/LoadMuseumScene match (`static bool g_bLoadErrors`, see Pass 11); all STUB bodies written; CGameSim ctor (0x4daba0, ctor takes one int at +0x948) and PlaceEquipment (0x4db080) match; 0x4d88a0/0x4d9130 were not function starts (DrawMuseum 0x4d90f0 replaces them); pass 5: Action (stats reset through `SSceneStats *stats = &m_stats`) and CreateUnitObject ((float) casts on the SetPosition arguments; context-sensitive tie, see pass 5) and LoadObjectLibrary (`while` + `goto next` keeps the extension loop top-tested; `CSceneLoader *ld = m_loader; g_bLoadErrors = false; ld->SetWorld(this)`) match; remaining: SetupSky (101 B: ColorToQuat IAT load and default-fog block scheduling), Message (11 B: case 11 float store after `pop edi`), CSceneLoader::Answer, LoadScene/LoadMuseumScene/DrawMuseum (register use, frame) (superseded: LoadScene/LoadMuseumScene match since pass 11, see Remaining STUBs); ??_GCSceneSector 0x4dab80 matches again (Kernel.h client view: implicit ~sSectorAlignedBox, pass 4) |
| gameinfo.cpp | 134/156 | (pass 6: emission order + 2 near-misses, see "Pass 6"; QueueMessage 0x4ef9e0 is nondeterministic, so 133 or 134) (pass 5: unchanged count, see below) fourth pass: no placeholders left. Match: SavePatrolsSection 0x4dbfa0 (idx, career, ini, keepStartDate), ReadPatrolsFile, LoadCareerEquipment 0x4dd990 / SaveCareerEquipment(career, idx) 0x4deba0 / ResetCareerEquipment 0x4eda80 (renamed: the old names had read/write swapped), UpdateReports, the constructor (#line 417/434/445), LoadCareer(idx, int mode), QueueMessage. Written but STUB: UpdateRenownInPatrol(sim) (x87 order of one bonus block), UpdateRenownForTest(sim) (stack slots), SaveCareerSection (regalloc), ReadCareerSectionFile(idx, ini) (3 spill slots permuted), ReadCareerFile (2 spill slots swapped), CheckDamageStatus 0x4f91d0 (was CheckTorpedoReports; 44-slot loop unrolled 4x by our cl), Serialize (regalloc, 11152 vs 10592 bytes; superseded: inline budget, 11104 B, see Remaining STUBs), Init 0x4f0c60 (was LoadGameInfoConfigs; 32 KB config loader, __LINE__ sites 2771/2774/2966/2969 set by the layout tool since pass 8, approximate), SetDatesForCareer (1 byte); plus the earlier STUBs. __LINE__ layout: re/archive/tools/game_gameinfo_layout.py (pads, or emits `#line N  // layout` where the code is longer than the original; run after every edit). Pass 5: SMedalGroup/SMedalCfg/CompSlots() merged into `SCompartmentCfg m_comps[4][15]` (+0x1cca84, basic.cfg Comp%d records; m_type, m_subs, m_slots, m_count, m_timeRecovery). |
| ConfigureMan.cpp | 5/5 | InitRanks matches (pass 5: `sMaterial *&m = s_rankMaterial; m->refcount++`) |
| GameInfoSensor.cpp | 35/36 | uses gameinfo.h + scene.h; Clone register choice |
| WaterObject.cpp | 22/26 | all bodies written; 0x502ac0 is not a function (removed); atexit thunk 0x51ce80 matches; pass 5: RenderTile, GetHeight, Action, RenderHorizon match (bodies corrected from the asm); RenderReflection 0x502180 matches (Kernel.h now gives sMaterial::SetGlobalPixelShader a `__declspec(noinline)` in-class body; annotation changed STUB -> FUNCTION in pass 8, 64/64 residues); SetupShaders 323 B (one `float c[13][4]` for ps c0..c1 + vs c2..c12; specular ?: copied through the FPU in sh3.exe), Render 400 B (dist2 stack home), ComputeHorizon, ctor |
| SunHalo.cpp | 10/12 | pass 11: RenderPostEffect matches (glare clamp is the macro `__min(1.0f, __max(0.0f, (v)))` and the high byte goes through an `unsigned char hi` local); Render/Update/RenderPostEffect bodies complete, x87 scheduling; RenderPostEffect also needs the SetGlobalPixelShader noinline change |
| Sea.cpp | 11/16 | pass 11: CSeaFoam::Update 1177 -> 7 B (body rewritten from the listing, SeaMesh::colors is at +0x64); pass 10: CSeaFoam ctor, SetDefaults, InitSeaFFT match (see Pass 10); x87 FFT/foam; 0x504720 belongs here (not SunHalo); pass 5: Init 220 -> 7 B (SeaComplex temp for the two Gauss() values, (float) casts against reassociation); pass 8: Init MATCHES (no `faz` local: `(float)az <= m_cutoff` in the test, and `(float)(exp(..) * dot * dot) * m_amplitude * 0.5f`); Gauss 3 B, SetDefaults, InitSeaFFT: not ordinal ties (constant at all 64 residues) |
| TerrainMaps.cpp | 7/10 | ctor 0x506b60 now STUB (7 B store/xor tie; superseded: not an ordinal tie per pass 8, see Remaining STUBs); ReadRaw (zero register in ebp here), ReadData not matched |
| TerUtils.cpp | 16/20 | GetSample matches; GetHeight (lat/h packed into the dead z arg slot in sh3.exe), AddPolarIce (register choice only, the constant products are NOT folded), BezierPatch, UpsampleHeights |
| Terrain.cpp | 32/38 | all bodies written; pass 5: PlaceLocations (m_hasLocations = false before the key) and Build (`int date = ...` before Find) match; UpdateNormals 159 -> 85 B (du/dd locals); left: AddForestObjects 7 B and Render 8 B (x87 scheduling ties; superseded: not ordinal ties per pass 8, see Remaining STUBs), EditLocations (sh3.exe keeps `* 1.0f`), Update, CTerrainSector ctor (register allocation) |
| Env.cpp | 10/11 | GetType: constant folding (fmul 0.001 kept separate in the original). ~CSeaEnv stays declared and defined out of line, because the original calls it (ICF 0x4c4d80). The CTerrainTypes ctor 0x50b2b0 has a 2-instruction tie: the reload order after EngFree in the inlined TVector::push_back. It depends only on how many declarations come before the ctor (dummy unused declarations flip it; blank lines and code after it do not). `#include "Terrain.h"` puts it in a long matching run (+0..+7 extra declarations all match), see pass 4 |
| Locations.cpp | 38/42 | pass 9: 0x50b660 matches with the sh3match cross-TU binding fix (??1logic_error owned by another TU is no longer bound by similarity); pass 4: _Insert/insert copies bind right (explicit instantiations moved above the annotation block); CMineFields::Load matches; left: (superseded: 0x50b660 matches since pass 9, see Remaining STUBs) 0x50b660 (binder: an `#if 0` name marker now binds ??_Gout_of_range, but its call to ??1logic_error (folded into G 0x480ff0, annotated in PageNetLobby.cpp) disagrees because sh3match binds ??1logic_error to the CNets::Load STUB 0x50c6c0 by similarity; needs a binder change, not source), CMineItem::Place, AddLine, CNets::Load, CLocations::Load (x87/register) |
| font.cpp | 18/20 | pass 5: Reload matches (`if (g) { delete g; g = 0; } else g = 0;`); ComputeLines 332 B (register allocation, tail merge), Render |
| total | (see agent reports) | |

Unit tests (all pass): E:\SH3\src\tests\game\{GameInfoSensor,Sea,font,TerUtils,gameinfo}\run_tests.py.
Corrections to the map above: 0x504340/0x504570/0x501e00/0x502210/0x504c60 and several gameinfo
entries (4e495f, 4e0000, 4f2810, 4f3a60, 4fb270, 4ffb90, 500000, 4fa5ee, 4e71b5) are mid-function
splits, not functions; 0x4f0c60 is one ~32 KB function. (Cause: the old sh3commands_dis splitter took 16-aligned targets of raw E8 bytes as starts; fixed 2026-10-28, see Pass 9.)

Second pass (piece A agent): gameinfo +8 (0x4dbd70, 0x4e3390, 0x4e1f00, 0x4e2070, 0x4fa8e0, 0x4ef240, 0x4f8f80, plus ~CGameInfo via the header change); WaterObject +4 (.bss order of the two sPixelShader globals: g_FoamShader name); Locations +2 (0x50b690; CNets ctor via explicit _Buynode/_Insert/insert instantiations ordering MineMap before LocationMap). Idiom: (float) casts / float-returning inline helpers stop cl from folding constant products (x*c1*c2); variable declaration order picks which dead argument slot a local reuses.

* WaterObject.cpp: line endings are LF after a sed -i pass; the original (CRLF vs LF) is unknown. Other game sources use CRLF.

Third pass (piece A, 2026-10-28): gameinfo 115 -> 124, Terrain 26 -> 30, TerUtils 15 -> 16, WaterObject 16 -> 17,
scene 36 -> 37 (denominator 47), Env 9 (flaps, see the table). Also CheckDepthReports(sim, float) and UpdateReports(int*, sim, float). Header changes: gameinfo.h SCareer/SHeadSet (moved from the .cpp)/SMedalGroup::m_leaveDays,
CGameInfo m_headSets[2] (+0x1bc32c), m_medalRenown[7] (+0x1d98e4), m_compCrew[11][15] (+0x1da0c8), m_onBoard[44]
(+0x1da38c); gameinfo_decls.h SCrewRec full layout and the crew/player globals. Signature changes that other pieces
must follow: CGameInfo::ReInitCareerFile/ReInitPatrolsFile(const char *player) (SH3/Pages/PagesK_ext.h still declares int),
ReadPatrolsFile(int, bool), CheckDamageReports(int kind, int side, CGameSimView*, bool), CheckHullReports(int side,
CGameSimView*, bool), UpdateMonitoring(int *msg, CGameSimView*, bool, int, int, bool, bool, int).
Idioms: cl unrolls constant-trip loops of 10..15 iterations (stores then show a scaled idx*0x174 index); a sprintf
key buffer shared by two loops shows up as one slot; sh3match counts of late gameinfo functions (QueueMessage,
PostLogMessage) depend on the __LINE__ layout: rerun gi/layout.py after any edit, including sed one-liners.

Pass 4 (Env/Locations + engine headers, 2026-10-28):
* Env: 9 -> 10/11. Tie experiment (Env.cpp with n unused `int dummyN();` declarations before the TU code):
  without Terrain.h, n = 0..12 gives DMMMMMDMMDMMM; with Terrain.h, n = 0..24 gives MMMMMMMMDMDMMDMMMDDDDDDMM.
  Any header change that adds declarations before the ctor shifts n. Rerun Env after header edits.
* Locations: 34 -> 37/42. Binder: sh3match breaks ties between byte-identical candidates by the distance
  from the annotation line to the first source line that names the function (`_Buynode(`, `_Insert(`).
  With the instantiations below the annotations, the LocationMap annotations were nearer and won the
  first (MineMap) copies, and the second pass then propagated the swap through the relocations. With the
  instantiations above the annotations, the tie falls back to annotation order. CMineFields::Load: store
  gridY through a reference (`int &gy = item->m_gridY; gy = GridY(z);`), then
  `item->m_key = LOC_GRID_KEY(item->m_gridX, item->m_gridY)` and `insert(value_type(item->m_key, item))`.
  Only this combination out of 40 variants (scratchpad envloc/v_mf5.py) matches.
* Engine headers: see ../ENGINE_HEADERS.md, "Game library pass 4".

Pass 5 (gameinfo/scene agent, 2026-10-28): counts unchanged (gameinfo 132/156, scene 38/47, GameInfoSensor
35/36, Terrain 31/38, Env 10/11).
* gameinfo.h: the 0x370-byte records at +0x1cca84 are one array `SCompartmentCfg m_comps[4][15]` (Init fills
  4 x 15, which ends exactly at m_academyBonus +0x1d98c4; no pad). It replaces SMedalGroup m_medals (framed
  0x2f4 bytes late), SMedalCfg m_medalCfg, CompSlots() and the GROUP_COMPARTMENT macro. FindMedal really
  looks up a crew slot id in the compartment table (name kept). Codegen identical (same displacements).
* Init 0x4f0c60: 28104 -> 30584 bytes (original 32400). Unrolled the per-year Z01_%d%d..S03_%d%d keys, the
  CONING_TYPE gun keys and the 7 gun sections (the original pushes each literal), and wrote the inlined
  CheckIndex(career, m_curPatrol, "Init") out. The string-literal sequence of Init now equals the original's
  (checked with scratch objstr.py vs a linear disassembly), so the remaining gap is register/stack-slot use.
* Serialize 0x4fb440 (11152 vs 10592): the original keeps 4 in ebx, the m_30 loop counter in edi, and puts
  WriteInt's `v` into the dead `stream` argument slot ([esp+0x2c]); ours rematerialises `mov ebp,4` per site.
  Declaration order of `s`/`i`/`j` changes nothing.
* SetDatesForCareer (lea base/index order at m_patrolArea's strcpy) and ReadCareerFile (k and the
  strength-reduced flotilla offset swap [esp+10h]/[esp+18h]) are register/slot ties: 14 source variants each
  (expression forms, separate/hoisted loop variables, while loop, declaration order) give the same bytes.
* Remaining `#line` directives in gameinfo.cpp: see Pass 6.
* Kernel.h ~sSectorAlignedBox phantom: not reproducible without changing ??_GCSceneSector; see
  ../ENGINE_HEADERS.md "Game library pass 5".

Pass 5 (piece A near-misses + x87, 2026-10-28): ConfigureMan 4 -> 5/5, font 17 -> 18, Terrain 30 -> 32, WaterObject 17 -> 21,
scene 38 -> 41 (other TUs unchanged; Env 10/11, Locations 37/42, GameInfoSensor 35/36 rechecked). Recipes:
* Read the STUB body against the asm first: RenderTile (c[3] = 0.5/m_5c, c[4..7] = m_sea +0xc4..+0xd0, `for (l = 1..5)
  if (l * lod > 1 || l == 5) { SetDrawListRange; break; }`, `lod <= 1`), GetHeight (period wrap via fabs/sign),
  Action (an uninitialised d[2] is added to m_bumpScroll[2] in sh3.exe), SetupShaders (one c[13][4] array) were wrong.
* Store kept early / value re-read: access through a reference or local pointer after the assignment
  (`sMaterial *&m = s_rankMaterial; m->refcount++;`, `SSceneStats *stats = &m_stats; stats->Clear(stats->enabled);`,
  `float *s = m_bumpScroll; s[0] += d[0];` makes the wrap loops reload; `int &n = m_lineCount; n = 1;`).
* Register choice: `if (p) { delete p; p = 0; } else p = 0;` (font Reload); a call argument computed into a local
  first (`int date = y * 100 + m; Find(date, type)`, Terrain Build); statement order can be the inverse of the
  emitted order (PlaceLocations: `m_hasLocations = false;` before `int key = ...` puts the key spill first).
* (float) casts on sub-products stop reassociation of x87 products (`(float)(exp(..) * dot) * dot * amp * 0.5f`,
  `(float)(max * scale) / cutoff * amp`, `(float)(dX * 0.1 - t[0])`).
* Aggregate init: an explicit trailing `0.0f` (sPoint u) moves its store into the explicit-initialiser group
  (RenderHorizon). `float fz` hoisting is done by cl itself (do not hoist by hand: WaterObject Render).
* Unrotated loop (codegen-recipes item 6) confirmed on scene LoadObjectLibrary: `while (i < n) { ...; i++; goto next; }`.
* x87 compare: write the condition so that the jp/jnp sense matches (`if (a > b) return 1;`, scene Message case 12).
* Needed engine header change (not applied, Kernel.h is shared): `sMaterial::SetGlobalPixelShader` is never
  register-cached in sh3.exe; as an in-class `__declspec(noinline)` body WaterObject 0x502180 MATCHES (tree copy test;
  Terrain, scene, SunHalo, Env unchanged).
* scene CreateUnitObject is a context-sensitive tie: the matching cast form changed after another agent edited
  scene.h (product-only cast before, whole-expression casts after). Recheck after scene.h edits.

Pass 6 (gameinfo, 2026-10-28): gameinfo 132 -> 134/156 (QueueMessage 0x4ef9e0 is nondeterministic: the same source
and command give MATCH or a 4-byte DIFF (+0x130) from run to run, so 133 or 134); scene 41/47, GameInfoSensor 35/36 and
Terrain 32/38 are unchanged; tests pass; buildtus ok; progress.py has 0 CONFLICTs.
* **Emission order.** Out of LCS (clemit explain --image, 0x4db650..0x5003a0): 35 -> 14. All 14 that are left are
  locator artefacts: operator new/delete "found" at 0x4db9a0 (the tail of ReleaseIDs); the ICF'd
  IExplosive::OnHit/OnCollision/OnImpact (0x4e1a10; was CGameEventListener::OnEvent/2/3) and ConfigObject/CGameInfoMsg::Serialize (located at 0x4e1a60, which is
  the middle of IsPlayerSubmerged); ??_GCGameInfo located at 0x4e4280 (byte-identical to ??_GCGameInfoMsg; ours is at
  the right place, 0x4f0230). The four `this`-adjusting ??_E thunks are also out. Counted against the real annotation
  addresses (all 118 annotated code functions), only 5 are out of place: IExplosive::OnHit (was CGameEventListener::OnEvent) and the 4 thunks.
  * The original's phases, derived from the model (TakeAlarmFlags has no TU references, so it is in place and so is
    everything before it): **in place** = 0x4db650..Insert, Load(617), SaveCareerSection..LoadCrewConfig,
    QueueMessage(4650), PostLogMessage(4693), TakeAlarmFlags, CheckContactsInRange, DeleteCurrentCareer,
    ComputeCrewQualification. **End sweep 1** = ??_GCGameInfo, SaveCareer, ReInitCareerFile, ReInitPatrolsFile,
    LoadCareerList, Init, SetCrewConfig, FindCareerSlot, NewCareerSlot, GetSavedFilesPerPatrol,
    CheckDamageStatus..UpdateReports, (CrewReport), CheckDepthReports, Serialize. **Sweep 2** = ctor(411), LoadCareer,
    SetDatesForCareer, OnEvent.
  * The source order that reproduces it (each deferred function is defined before something it calls):
    P1 in address order (ctor before SavePatrolsSection) | Insert | Load | LoadCareer, SetDatesForCareer, OnEvent
    (before ReInit*/CrewReport -> sweep 2) | SaveCareer, ReInitCareerFile, ReInitPatrolsFile, LoadCareerList (before
    SaveCareerSection/ReadCareerFile/ReadPatrolsFile) | SaveCareerSection..ResetCareerRecord | Init | SetCrewConfig,
    FindCareerSlot, NewCareerSlot, GetSavedFilesPerPatrol | SortSavesByDate, LoadCrewConfig | CheckDamageStatus..
    UpdateReports | CrewReport, QueueMessage, PostLogMessage | TakeAlarmFlags, CheckContactsInRange,
    DeleteCurrentCareer, ComputeCrewQualification | CheckDepthReports | Serialize.
  * `~CMsgList` is no longer an in-class body. It is declared in gameinfo.h and defined `inline` in gameinfo.cpp right
    after RemoveAll. As an in-class body its IL sits at the class (header) and waits for RemoveAll, which defers
    ~CGameInfo. The original compiles ~CGameInfo in place (0x4e4460), and the CGameInfo vftable-only virtuals follow it.
  * The CGameInfoStream helpers are declared in the class and defined `inline` after Serialize. This defers
    Serialize into the end phase (inlining is unchanged).
  * The ??_E thunks: cl 13.10 puts adjustor thunks after the last in-place function in every form tried (scratch
    tests: dllimport/plain bases, in-class/out-of-line dtor, delete/new/new[] users after the dtor). The original has
    them right after the vftable-only virtuals. Open.
  * Extern declarations that used to sit between functions are now one block at the top of gameinfo.cpp.
  * re/archive/tools/game_gameinfo_layout.py now keeps the file's function order and only pads or inserts `#line` in front of
    the site units (ctor 417, Load 617, CrewReport 4639, QueueMessage 4650, PostLogMessage 4693). It checks all 12
    sites, including Init's 2771/2774/2966/2969.
* **`#line` directives now:** `#line 606  // layout` before CMsgList::Load. Source order needs about 1700 lines of
  in-place functions in front of Load, while the original had them in about 600 lines. Init's manual 2771/2774/2966/2969
  stay, because Init is still not its original size. `#line 4627` (CrewReport) is gone: the site is reached with padding.
* **Near-misses.** ReadCareerSectionFile 0x4e8e90 and UpdateRenownForTest 0x4e2c10 MATCH with **one counter
  variable per loop** (separate `int` per `for`). Shared counters give permuted spill slots. With per-loop counters
  SaveCareerSection 0x4e4940 is identical up to +0x68c. From there: the operand order of the flotilla address
  (theirs `edi+offset` first, then the career base) and the function is 16 bytes short (10038 vs 10054). The same
  trick does not help ReadCareerFile (35 B). UpdateRenownInPatrol (x87 order in the m_32 bonus block): 12 forms of
  `renown`/`m_41c` updates and operand orders give identical code. CheckDamageStatus: `continue`, `while`, `== 0`,
  `bool` temp, hoisted count and node-variable forms all still unroll the 44 loop 4x, or change nothing. (A variant that
  calls IsCrewSlotFilled(i) does not unroll, but it is semantically wrong.) The node is also not reloaded at the loop
  head, and the counter slots are permuted.
* sh3match ties byte-identical thunks by the nearest source line naming them, so `#if 0` markers `_ECGameInfoMsg()`
  and `_ECGameInfo()` sit under the 0x4e42e0/0x4e45b0 annotations (without them the reorder swapped them and
  progress.py reported a CONFLICT).
* Sandbox: E:/SH3/re/experiments/gamelib/gi_w (copy with absolute /I paths; sbx.py redirects sh3match.PROGRESS and
  TEMP; vrun.py = variant runner printing size and first diff; run the layout tool on src only).

Pass 7 (gameinfo STUBs, 2026-10-28): counts unchanged (gameinfo 134/156, scene 41/47, GameInfoSensor 35/36, Terrain 32/38);
tests pass. `#line` directives unchanged (`#line 606` before CMsgList::Load; Init's 2771/2774/2966/2969).
* Serialize 0x4fb440: the inline/out-of-line split did NOT match. Call sequence (R=ReadInt 0x409430, W=WriteInt
  0x429230, S=WriteString, B=ReadBytes) of the original: RRR S B RRRRR (WR)x20; ours was RRR SerializeString-call
  R x12 (WR)x13. `ReadString` is now plain `inline` (was __forceinline), so SerializeString is inlined as in the
  original (11152 -> 11104 bytes). Remaining structural gap: our WriteInt stays inlined at the 7 m_tubeCounts sites;
  the original calls 0x429230 from m_tubeCounts[0] on. Register allocation (4 in ebx, counter in edi) cannot be judged
  before that is fixed. Tried without effect on the W cut-off: bool-returning SerializeInt/SerializeByte/
  SerializeString (moves SerializeByte out of line), int&/float& SerializeInt overloads, branch order and ternary,
  declaration/definition order of the helpers, 7 WriteInt/3 ReadInt body forms (buffer[pos+k], src pointer,
  *p++, loop; most change the cut-offs in other places), dummy statements in WriteInt/ReadInt/Serialize. The /Ob1
  budget is not a simple running total (an extra statement in Serialize's prologue moved W later).
  Byte form check: WriteInt with `((unsigned char *)&v)[3..0]` MATCHES 0x429230 out of line (scratch test); the
  shift form in SH3/Pages/PageBarracks.cpp (STUB) is what makes that one differ.
  Scratch tools: re/experiments/gamelib/gi7 (cs.py prints the call sequence of a variant, vr.py = multi-replace
  variant runner, sdiff.py = normalised structural diff of a --show listing).
* Init 0x4f0c60: most of the 1816-byte gap is import calls: ours caches sprintf/GetPrivateProfile* in ebx/edi and
  calls `call reg` (2 bytes), the original uses `call [imp]` (6 bytes) at most sites and keeps `this` in ebx. So a
  register-pressure difference, not missing code.
* SaveCareerSection 0x4e4940: per-site schedule in the flotilla loop (original: vtable load, `lea ecx,[edi+eax]`,
  then m_careers[career]); 11 more forms (subscript operand swaps, &/->, while, ++fl, unsigned, scoped counter) give
  the same bytes.

## Pass 7: symbol-ordinal ties (see re/archive/docs/codegen-recipes.md item 11)

The "fragile" matches noted in pass 4 (Env 0x50b2b0), pass 5 (scene CreateUnitObject) and pass 6
(gameinfo QueueMessage 0x4ef9e0) are not random: cl ties depend on c1xx symbol ordinals mod 64
(string literals at first use, in-class inline bodies at class end). Env.cpp and gameinfo.cpp now
carry an ordinal pin before the first #include (unused inline returning the critical literals +
typedef names chosen by a 0..63 sweep). These pins are NOT original source (like the #line
directives); Env is robust, gameinfo tolerates +-21 declarations before CMsgRecord in
gameinfo.h. scene CreateUnitObject was not a tie (it matches at all residues).

## Pass 8: ordinal sweep of the scheduling-tie STUBs (2026-10-28)

Counts: Sea 7 -> 8/16 (Init 0x504890), WaterObject 22/26 (RenderReflection already matched; STUB -> FUNCTION);
all others unchanged (gameinfo 134/156, Env 10/11, scene 41/47, Locations 37/42, Terrain 32/38, TerrainMaps 7/10,
TerUtils 16/20, font 18/20, SunHalo 9/12, GameInfoSensor 35/36, ConfigureMan 5/5). Unit tests pass.

**Ordinal pins in game/ (all marked `// ORDINAL PIN`, none in headers):**
| TU | pin | protects | window |
|---|---|---|---|
| Env.cpp | `EnvLiteralPin` (17 literals of the ctor) + 12 typedef names `EnvPin0..11` | CTerrainTypes ctor 0x50b2b0 | 8..17 names |
| gameinfo.cpp | `GameInfoFilePin` (`__FILE__`) + 17 typedef names `GiPin0..16` | QueueMessage 0x4ef9e0 | 43/64 residues, -21..+21 declarations (re-measured pass 8) |

No new pins: none of the swept STUBs is an ordinal tie. Sweep (re/experiments/gamelib/tie/possweep.py: n = 0..63
typedef names prefixed to one source line, so __LINE__ stays; fresh frozen tree tie/tree8) at the top of the TU
and directly above the function; every function gave the **same bytes at all 64 residues** at both positions:
gameinfo SetDatesForCareer (1 B), ReadCareerFile (35), UpdateRenownInPatrol (202), CheckDamageStatus (1056),
SaveCareerSection (6788); Sea SetDefaults, Gauss (3), Update, CSeaFoam ctor/Update, SeaFFT/Inv, InitSeaFFT;
Terrain AddForestObjects (7), UpdateNormals, CTerrainSector ctor, EditLocations, Render (8), CTerrain::Update;
TerrainMaps ReadRaw, ReadData, ctor (7); scene SetupSky (101), Message (11); TerUtils UpsampleHeights,
BezierPatch, AddPolarIce, GetHeight; font ComputeLines; WaterObject SetupShaders, Render; SunHalo Render;
Env GetType (18); Locations Place, Load. So these are real codegen/source differences, not ties.
Source variants tried without effect (all give identical bytes): SetDatesForCareer strcpy source (9 forms);
Gauss log/sqrt/return forms (8); Terrain Render `proj->z * tr->t[2] + proj->w` (13 forms: operand order, casts,
temps, split +=); scene Message case 11 (7 forms: local float, union, other arg slots); Env GetType (6 forms of
the m_dimX load / `w` local); AddForestObjects x/z/angle forms (7, none closer).
* Locations 0x50b660: not codegen (0 byte diffs). An `#if 0` binder name marker `_Gout_of_range()` makes sh3match
  bind ??_Gout_of_range instead of ??_Glength_error; it still fails one reloc because sh3match binds
  ??1logic_error (folded into G 0x480ff0, annotated in SH3/Pages/PageNetLobby.cpp) to the CNets::Load STUB
  0x50c6c0 by similarity. Fix needs sh3match to skip functions annotated in other TUs (tool change, not done).
* gameinfo Init `#line 2771/2774/2966/2969`: an ordinal pin cannot replace them (they set __LINE__, pins set
  symbol ordinals). They are replaced by the layout mechanism instead: the four copy loops of each grow block are
  written one per line (2771..2774 and 2966..2969 follow from the line spacing, presumably the original
  layout), and re/archive/tools/game_gameinfo_layout.py now treats Init as a site unit (`#line 2690  // layout` in
  front of Init, like `#line 606` before CMsgList::Load) plus 14 padding lines inside Init before the 2966
  block. One directive instead of four manual ones; the remaining one is unavoidable while Init's source
  order (end-sweep phase, see Pass 6) puts it after ~3500 lines. The layout tool also no longer adds a blank
  line to the header on each run (81 accumulated blank lines collapsed; the ctor padding absorbs them), and
  takes an optional path argument (for tree copies).

## Pass 9: inlining-limit hypothesis for Init / Serialize (2026-10-28)

Counts unchanged except Locations 37 -> 38/42 (sh3match cross-TU fix, not source). Re-baselined: gameinfo 134/156,
scene 41/47, ConfigureMan 5/5, GameInfoSensor 35/36, WaterObject 22/26, SunHalo 9/12, Sea 8/16, TerrainMaps 7/10,
TerUtils 16/20, Terrain 32/38, Env 10/11, font 18/20. Sandbox: re/experiments/gamelib/pa (tree copy, sv.py variant
runner on a cut-down ser.cpp = gameinfo.cpp's extern block + Serialize + stream helpers, which compiles to the same
11104 bytes / call sequence in ~2 s; sseq.py prints the R/W/S/B/b/t call sequence and checks the out-of-line
WriteInt/ReadInt against 0x429230/0x409430; cseq.py = import call sequence with `call reg` resolved).
* **Init 0x4f0c60: NOT an inlining problem.** The old piece listing (A/a.asm, old sh3commands_dis) had a hole at
  0x4f65d0..0x4f7870 (it started a "function" mid-instruction, printed nothing; tool fixed + a.asm regenerated 2026-10-28), which made the original look like it had
  110 fewer calls. With a capstone linear sweep (pa/lin.py) the original's 628 calls (import, callee, order) are
  identical to ours. Differences are register/frame only: original `this` in ebx, GetPrivateProfileInt in ebp (ours
  too), sprintf called `[imp]` at its first 17 sites and cached in esi only from the inlined CheckIndex at 0x4f39a0
  (ours caches it in ebx from the start), frame 0x15d0 vs ours 0x1588 (0x48 more stack locals in the original).
* **Serialize 0x4fb440: the inline cut-offs ARE an inlining-limit effect, but no header placement explains them.**
  Measured model of cl 13.10 /Ob1: in source order, a callee is inlined while its size <= a threshold that shrinks
  slowly as the caller grows; callees above an absolute limit are never inlined (R0 is at the limit: one more statement
  and ReadInt is never inlined; WriteInt has ~1 statement of headroom). Consequences: callee size (statements AND
  locals) moves its own cut-off a lot (one dead local in WriteInt = 1-2 sites earlier, one `size += 0;` = 3 sites);
  extra code in SerializeString/ReadString or 1..16 statements in Serialize itself barely matters; a refused
  ReadString moves the W cut later. `__forceinline` on SerializeInt/SerializeString/ReadByte/WriteByte changes
  nothing; on SerializeByte it only stops the byte-site refusals ('b') that a bigger WriteInt causes; on ReadString it
  refuses SerializeString. In-class vs out-of-class inline and definition order: no effect (pass 7).
  Target sequence: RRR S B RRRRR (WR)x20. Ours: RRR S B R x12 W... Closest found: WriteInt with 5 extra dead locals
  (`n = pos + 4`, `x = v`, `b = buffer`, `bool r`, `k = 4`; out-of-line copy still matches 0x429230) + forceinline
  SerializeByte gives RRRR S B RRRRR (WR)x20 (W cut exact, R cut one site early, 10753 B); no ReadInt form that keeps
  0x409430 is smaller, and the ~60 combinations of WriteInt size x byte-helper forms (void WriteByte, hand-inlined read
  or write half of SerializeByte, ternaries, ReadString/SerializeString forms) never hit both cut-offs. So the original
  helpers differ in shape/size from ours in a way not recovered; even with the right sequence the register allocation
  (4 in ebx, counter in edi, frame 0x18) is still to be matched. Left as STUB (src unchanged).

## Pass 10: larger STUBs (2026-10-28)

Counts: Sea 8 -> 11/16 (CSeaFoam ctor 0x5050b0, SetDefaults 0x504720, InitSeaFFT 0x505f60); all others unchanged
(gameinfo 134/156, scene 41/47, ConfigureMan 5/5, GameInfoSensor 35/36, WaterObject 22/26, SunHalo 9/12, TerrainMaps 7/10,
TerUtils 16/20, Terrain 32/38, Env 10/11, Locations 38/42, font 18/20). Unit tests pass. Bodies were checked against a
capstone linear sweep (re/experiments/gamelib/pa/lin.py; the old a.asm had holes). Sandbox: re/experiments/gamelib/p10
(tree copy; c.sh, vr.py and sbx.py with TEMP on E:, fd2.py = fdiff against the linear sweep with a mismatch score,
sizes.py = our size vs funcs.txt per STUB, fsub.py = replacement inside one function).
* **Matched recipes.** CSeaFoam ctor: `for (i = 0; i < 12; i++)` with `i + 1` in the sprintf and `m_frames[i]` (the
  `i++` at the top of the body made the frame pointer an extra induction variable). SetDefaults: store m_dispersion
  through a reference (`float &dispersion = m_dispersion; dispersion = 0.08f;`), otherwise cl hoists it next to the
  other 0.08f store. InitSeaFFT: read the exponent byte (`*(unsigned char *)((char *)&f + 3)`, keeps the store back of the
  shifted bits) and `rev++` in the for-increment after `k--`.
* **Header changes.** Env.h: `CSeaEnv::m_path[512]` (was 256): LoadScene/LoadMuseumScene frames are 0x700/0x238 in sh3.exe,
  exactly 0x100 more than ours. scene.h: CSiblingSwitch ctor appends with `parent->child = sibling; pp = &parent->child;
  for (o = *pp; o; o = *pp) pp = &o->sibling;` (sh3.exe reloads *pp after the store). Env, Terrain, SunHalo, scene and
  GameInfoSensor counts rechecked.
* **scene LoadScene 0x4d7fe0 / LoadMuseumScene 0x4d8a00: 3 B each** (were ~1800/1250). Fixes: the shadow class test is
  `char *shadowName = shadow ? shadow->name : 0; if (shadow && !YesNo(..)) shadow->name = "xxx";` (the `shadowName = 0`
  block is placed out of line by jump threading); `double x = player->m_dX * 0.1` (not float); sizeX/sizeZ both before the
  two flag stores; `m_camPitch = angles[1]` before `m_camYaw = angles[0]`; `if (!(m_848 > 0.0f))`; the terrain origin node
  through `float *dst = m_810->local.t, *src = World()->local.t`. Left: sh3.exe stores g_bLoadErrors after the pushed
  GetRuntimeClass argument (5 statement orders/forms and a 0..63 ordinal sweep at two positions: same bytes).
* **SunHalo RenderPostEffect 0x504170: 8 B short** (was 1099 diffs). Quad initialiser without w/h locals (the original
  computes w and stores pts[1].x/pts[2].x before computing h); droplet v as `pts[0].v = ..; pts[1].v = pts[0].v;
  pts[2].v = pts[0].v - speed;`; the glare clamp as a `__forceinline` float helper (plain `inline` is not inlined under
  /Ob1 here). Left: sh3.exe compares 1.0f against an FPU copy (`fld st(0)` .. `fstp st(0)`) and branches je (6 clamp forms
  tried).
* **WaterObject.** SetupShaders 6 B (was 323): constant stores after the copies in source order (c8/c9/c0/c11/c10 group),
  `c[0][0] = c[0][1] = c[0][2]`, specular through a float local. Left: register choice for m_foam->m_14 / reloaded
  m_program. Render: size now matches (`FastInvSqrt(d) * FastRcp(d)` order, centre through a pointer); left: dist2 keeps a
  stack home. Ctor body corrected (m_lodStart chain loop: sh3.exe reloads m_lodStart[1]; vertex/normal row pointers;
  centre pointer); left: EngAlloc in ebx instead of ebp and loop slot choice. ComputeHorizon: clip code identical; left:
  three z induction variables in sh3.exe, slot choice.
* **Checked, no source fix found (3 attempts each):** Sea FFT kernels (spill choice of the butterfly: sh3.exe spills `im`
  into the dead n arg slot, ours spills the re difference), CSeaWaves::Update (41 B short; displacement operand order
  fixed to `im * k0 + re * k1`), Gauss; SunHalo Render/Update (register allocation from the prologue on); scene SetupSky,
  DrawMuseum (frame 0x10 smaller), Answer; Locations CMineItem::Place (minDepth kept on the FPU, 5 forms), font
  ComputeLines; TerUtils GetHeight, UpsampleHeights (inner loop unrolled in both; strength reduction differs);
  Terrain CTerrain::Update (shared loop counter forms give identical bytes); gameinfo SaveCareerSection (the flotilla
  address operand order; no body error with the new listing).
* Pitfalls: Git Bash rewrites arguments that start with `//` (path conversion) -- set `MSYS_NO_PATHCONV=1` before passing
  `// STUB` strings to scripts; parallel sh3match runs in one TEMP dir give wrong counts; sbx runs (PROGRESS redirected)
  show GameInfoSensor 32/36 (cross-TU binding needs the real progress), the src run gives 35/36.

## Pass 11: near-miss STUBs (2026-10-28)

Counts: scene 41 -> 43/47 (LoadScene 0x4d7fe0, LoadMuseumScene 0x4d8a00), SunHalo 9 -> 10/12 (RenderPostEffect
0x504170); all others unchanged (gameinfo 134/156, ConfigureMan 5/5, GameInfoSensor 35/36, WaterObject 22/26, Sea 11/16, TerrainMaps 7/10, TerUtils 16/20, Terrain 32/38, Env 10/11, Locations 38/42, font 18/20; re-run with the fixed sh3match). Unit tests pass. Sandbox: re/experiments/gamelib/p11 (variant files;
fvar.py builds a vr.py variants file whose anchor is a whole function, mk.py swaps a function into a copy).
* **Static vs extern global changes store scheduling.** The g_bLoadErrors store was scheduled after the GetRuntimeClass
  push only when the global is a file `static` (an extern, a global defined in the TU, an anonymous-namespace global,
  volatile, char/int types, a struct member: all identical, wrong). cl treats a static whose address is never taken as
  not aliased by the `m_loader->m_2255` pointer store, so the store no longer waits for it. g_bLoadErrors is now
  `static bool g_bLoadErrors;` on scene.cpp line 5 (extern removed from scene_decls.h). 0x5661b0..0x566639 are referenced
  only from scene code, so these globals are probably all scene.cpp statics (piece E has them in its .bss range;
  making the other ones static changed no scene STUB). Worth trying elsewhere when a global store is scheduled
  differently from an otherwise identical body.
* **SunHalo RenderPostEffect.** The `fld st(0)` / `fstp st(0)` copy around the 1.0 compare is the macro form: the
  argument expression is a CSE kept on the FPU stack and each use is a copy. `#define Clamp01(v) (__min(1.0f, __max(0.0f,
  (v))))` gives the exact clamp; with it cl evaluates both clamps before the first FtoB, fixed by
  `unsigned char hi = FtoB(Clamp01(..) * 255.0f);` before the MAT_COLOR store (a `lo` local as well also matches).
* **Sea CSeaFoam::Update (STUB, 7 B).** Rewritten from the listing: `if (m_active) { if (m_wind < m_minWind) {..clear..;
  return; } } else { if (m_wind < m_minWind) return; m_active = true; }` (no `calm` bool); `verts = mesh->verts` local
  and a per-row `v = verts + z * 65` inside the z loop; z and x run 0..63 with `(z +- 1) & 63` / `(x +- 1) & 63`
  (gives the stack down-counters); curvature terms in the order r1/d3 + left/d0 + right/d1 + r0/d2; `m_maxSlope >
  m_minSlope`, `1.0f < t`; foam accumulated as `g_seaFoam_d9[z * 64 + x] = add + ..` (pointer IV in ebx); the clamp
  pass as `for (z = 0; z < 4096; z += 64) for (x ..) g_seaFoam_d9[z + x]` (not unrolled, signed `jl`); `m_frameCount *
  (frame / m_frameCount)`. Sea.h: SeaMesh gets `void *_unk_0x60` (colors is at +0x64; ours wrote +0x60). Left: the
  `lea eax,[eax+eax*2]` of the right-neighbour index comes after the d0 `fstp` in ours (17 forms of the d0/d1
  statements, locals and loop variables; 0/64 residues in an ordinal sweep at two positions).
* **WaterObject SetupShaders (STUB, 6 B) unchanged.** 20 forms of the errorText read (member, cast, local, inline
  helpers, reference), the m_14 copy (local, int copy, order) and the `if (m_program)` test give identical bytes:
  sh3.exe loads the post-Enable m_program into eax (ours reuses ecx, the register of the pre-call value).

## Remaining STUBs (status after pass 11)

Consolidated view (2026-10-28) of every `// STUB: SH3 0x...` annotation in game\*.cpp, measured with
`python E:\SH3\re\archive\tools\sh3match.py <TU>.cpp` run serially from the game directory. No `// FUNCTION:`
annotation currently DIFFs: every non-matching function is a STUB, and the counts are scene 43/47, gameinfo 134/156,
ConfigureMan 5/5, GameInfoSensor 35/36, WaterObject 22/26, SunHalo 10/12, Sea 11/16, TerrainMaps 7/10, TerUtils 16/20,
Terrain 32/38, Env 10/11, Locations 38/42, font 18/20 (381/439). This table supersedes the per-pass "left:" notes above.

Columns: **diff** = byte diffs (+ reloc errors) reported by sh3match; **ours/orig** = compiled size / original size in
bytes (original = Ghidra body or the int3-padded end; `~` = boundary not certain, a jump table or a mid-function Ghidra
start is in the way). Categories: *sched* = scheduling tie between independent instructions (not a symbol-ordinal tie
unless stated); *regalloc* = register allocation; *slots* = stack-slot assignment; *x87* = x87 operand/stack order;
*inline* = /Ob1 inline budget; *binder* = sh3match binds another symbol to the annotation, so the number is not the
function's own diff; *recon* = body not (fully) reconstructed. "Ordinal sweep" = the pass 8/10/11 0..63 typedef-prefix
sweep (re/experiments/gamelib/tie/possweep.py): "not a tie" means identical bytes at all 64 residues.

| TU | address | function | diff | ours/orig | cat. | diagnosis and what was tried | next idea |
|---|---|---|---|---|---|---|---|
| Env | 0x50b020 | CTerrainTypes::GetType | 18 (+2 reloc) | 169/169 | sched | First `fmul 0.001` issued before the m_dimX load in sh3.exe; reloc errors are the 0.001 constant placement. Ordinal sweep: not a tie (pass 8); 6 forms of the m_dimX load / `w` local (pass 8). | `(float)` cast or float-returning inline helper around the scaled term to stop folding/reordering (pass 5 idiom). |
| GameInfoSensor | 0x501170 | CGameInfoMonitoringSensors::Clone | 0 | 94/94 | **MATCH (pass 12)** | `m_isShip = o.m_isShip;` right after `m_sim = o.m_sim;` in the inline copy ctor (GameInfoSensor.h, edited by the Menu agent): the byte is then loaded into cl right after the m_sim copy, as in sh3.exe (the `bool sub` local gave al). | - |
| Locations | 0x50b740 | CMineItem::Place | 70 (+3) | 612/612 | x87 | minDepth kept on the FPU (`fst`) instead of stored/reloaded; 8 bytes less frame. 5 forms (pass 10); ordinal sweep: not a tie. | Make minDepth a `double` or read it back through a pointer so cl keeps a stack home. |
| Locations | 0x50c390 | CMineFields::AddLine | 342 (+8) | 794/802 | regalloc | Logic complete; owner not kept in edi, x87 slots differ. | Hoist `SimUnit *owner` into a local used at every site; check loop form (unrotated `while`, recipe item 6). |
| Locations | 0x50c6c0 | CNets::Load | 775 (+28) | 983/1015 | regalloc | Logic complete; zero in edi, x87 stack use differs. Also absorbs the ??1logic_error binding by similarity (pass 8/9). | Per-loop counters (pass 6 idiom); zero via `int zero = 0` local is not original-like, try `NULL` vs `0` stores. |
| Locations | 0x50d420 | CLocations::Load | 172 (+8) | 752/759 | x87 | ftol order of lat/long, ebx/ebp for `this`. Ordinal sweep: not a tie. | Swap lat/long conversion statements; compute both into locals before the call. |
| Sea | 0x504800 | CSeaWaves::Gauss | 3 (+2) | 134/134 | x87 | `pop esi` / fxch order. 8 log/sqrt/return forms (pass 8); ordinal sweep: not a tie; 3 more attempts pass 10. | Low odds; try `static` locals or making the seed a file `static` (pass 11 aliasing trick). |
| Sea | 0x504b30 | CSeaWaves::Update | 787 (+73) | 1335/~1367 | x87 | 1.4 KB x87 body; displacement operand order fixed to `im * k0 + re * k1` (pass 10), still ~30 B short. | Re-read against the linear sweep (pa/lin.py) for a missing statement before regalloc work. |
| Sea | 0x505240 | CSeaFoam::Update | 7 (+4) | 1217/1217 | sched | `lea` of the right-neighbour row offset scheduled after the d0 `fstp` in ours. 17 forms of d0/d1 statements/locals/loop vars; ordinal sweep at 2 positions: 0/64 (pass 11). | Make g_seaFoam_* file `static` (pass 11 static-global aliasing trick). |
| Sea | 0x505710 | SeaFFTInv | 435 (+14) | 673/672 | x87 | Butterfly: sh3.exe spills `im` into the dead n arg slot, ours spills the re difference. 3 attempts (pass 10); ordinal sweep: not a tie. | Declare the im temp before re / reuse `n` as a float-sized local; try the order of the two butterfly halves. |
| Sea | 0x5059b0 | SeaFFT | 436 (+13) | 671/670 | x87 | Same as SeaFFTInv. | Same; fix one, port to the other. |
| SunHalo | 0x503940 | CSunHalo::Render | 680 (+13) | 925/918 | regalloc | x87 scheduling of the four rotated corners; register allocation differs from the prologue on (pass 10, 3 attempts); ordinal sweep: not a tie. | Apply the RenderPostEffect recipes (macro clamp, `unsigned char hi` local, quad initialiser without w/h locals). |
| SunHalo | 0x503ce0 | CSunHalo::Update | 585 (+23) | 826/848 | regalloc | Occlusion-query visibility; register allocation from the prologue on (pass 10). 22 B short. | Re-check body against the linear sweep first (size gap suggests missing code). |
| TerUtils | 0x507670 | UpsampleHeights | 837 (+5) | 902/1035 | regalloc | Inner loop unrolled in both; loop strength reduction differs (pass 10). 133 B short. Ordinal sweep: not a tie. | Pointer-IV forms (`float *dst` incremented) vs indexed; check body for missing edge handling. |
| TerUtils | 0x5070f0 | BezierPatch | 528 (+6) | 591/595 | slots | Logic complete; 3 extra stack slots, loop counters kept differently. Ordinal sweep: not a tie. | One counter variable per loop (pass 6 recipe for permuted/extra slots). |
| TerUtils | 0x5074b0 | CTerrainTiles::AddPolarIce | 154 (+9) | 437/437 | regalloc | sh3.exe adds m_data to m_sizeX*y before indexing x; ecx/edx swapped in the lat == 85 branch. Constant products NOT folded. Ordinal sweep: not a tie. | Row pointer local (`float *row = m_data + m_sizeX * y; row[x]`). |
| TerUtils | 0x507f70 | CTerrainTiles::GetHeight | 72 (+4) | 307/~315 | slots | One extra stack slot: lat/h not packed into the dead x/z arg slots. 3 attempts (pass 10); ordinal sweep: not a tie. | Declaration order of lat/h vs fx/fz (pass 2 idiom: declaration order picks the dead arg slot). |
| Terrain | 0x508470 | CTerrainSector::AddForestObjects | 7 | 482/482 | sched | `faddp` after the push of RandomFloat(0, 360). 7 x/z/angle forms (pass 8); ordinal sweep: not a tie. | Angle into a local before the position sum, or static-global trick. |
| Terrain | 0x508920 | CTerrainSector::UpdateNormals | 85 | 1131/1131 | slots | Load order of the 3x3 neighbourhood, dx0/dx1 spill slots, register choice in the normal copy. 159 -> 85 B with du/dd locals (pass 5); ordinal sweep: not a tie. | Neighbourhood through row pointers; per-loop counters. |
| Terrain | 0x509230 | CTerrainSector ctor | 602 (+5) | 1072/1082 | regalloc | Zero in ebx instead of ebp; face-index add order (i loaded per use). Ordinal sweep: not a tie. | Face index via a running `int face` local; `if (p) .. else p = 0` register idiom (pass 5). |
| Terrain | 0x50a1d0 | EditLocations | 248 (+10) | 517/530 | x87 | sh3.exe keeps `(k9 - k1) * 1.0f`; cl folds it. Ordinal sweep: not a tie. | `(float)` cast or float-returning inline helper for the factor (pass 2 idiom) so the multiply survives. |
| Terrain | 0x50a3f0 | CTerrainSector::Render | 8 | 709/709 | x87 | Operand order of `proj->z * tr->t[2]`. 13 forms (operand order, casts, temps, split +=; pass 8); ordinal sweep: not a tie. | Access through a local pointer (`float *t = tr->t`), reference trick. |
| Terrain | 0x50a9c0 | CTerrain::Update | 460 (+4) | 939/983 | regalloc | Zero in ebp, loop counter kept in memory; shared loop counter forms identical (pass 10). 44 B short. | Re-check body for missing code (size gap); then per-loop counters. |
| TerrainMaps | 0x506080 | CTerrainMap::ReadRaw | 409 (+13) | 487/516 | regalloc | Zero kept in ebp, arg-slot reuse differs. Ordinal sweep: not a tie. 29 B short. | Re-check body; then declaration order of locals (dead-arg-slot reuse). |
| TerrainMaps | 0x506330 | CTerrainMap::ReadData | 821 (+2) | 854/912 | regalloc | Register/stack slot assignment; 58 B short, similarity 4%. Ordinal sweep: not a tie. | Body review against the linear sweep (likely structural difference). |
| TerrainMaps | 0x506b60 | CTerrainMaps ctor | 7 | 282/282 | sched | m_buffer stored before the `xor eax,eax` of the inlined memset. Ordinal sweep: not a tie. | Store m_buffer through a reference (pass 5 "store kept early" idiom). |
| WaterObject | 0x501870 | CWaterObject ctor | 1127 (+41) | 1537/1511 | regalloc | Body checked in pass 10 (m_lodStart chain, row pointers, centre pointer). EngAlloc cached in ebx instead of ebp; loop counter register/slot choice. 26 B long. | Find the 26 extra bytes first (diff listing); per-loop counters. |
| WaterObject | 0x5022c0 | CWaterObject::SetupShaders | 6 | 1040/1040 | regalloc | m_foam->m_14 (edx) and reloaded m_program (eax) after Enable. 20 forms (pass 11); ordinal sweep: not a tie. | Kernel.h: check whether `Enable` is declared so cl knows it can clobber m_program (noinline / member vs free). |
| WaterObject | 0x502930 | CWaterObject::ComputeHorizon | 891 (+33) | 1788/1793 | regalloc | Clip code matches; sh3.exe keeps z, z-64, z-128 as three induction variables (ours strength-reduces qz*64); slot choice; p[2]*m_18 order. | Write three explicit running variables (`z0 += 64; z1 += 64; ...`). |
| WaterObject | 0x503400 | CWaterObject::Render | 174 (+5) | 966/966 | x87 | Size matches; dist2 has a stack home in ours, sh3.exe keeps it on the FPU and stores each inline argument; tileX/tileZ slot order. Ordinal sweep: not a tie. | Pass dist2 straight into the inline calls (no named local); swap tileX/tileZ declarations. |
| font | 0x50e280 | CFontBase::ComputeLines | 332 (+6) | 675/675 | regalloc | sx kept in ebp for GetWordWidth; sh3.exe tail-merges the two line-break blocks. 3 attempts (pass 10); ordinal sweep: not a tie. | Single shared line-break block via `goto` so cl does not duplicate it. |
| font | 0x50e530 | CFontBase::Render | 770 (+16) | 1773/1770 | recon | 1.7 KB render loop not matched; body approximate. | Rewrite from the linear sweep. |
| gameinfo | 0x4e10e0 | CGameInfo::ResetPatrolState | 326 (+9 reloc) | 415/399 | regalloc | Measured 2026-10-28: the current sh3match (definition-line binding) already binds `ResetPatrolState` to this annotation, so no `#if 0` marker was needed. Similarity 21%: ours is 16 bytes longer, so everything after the first difference is shifted. Comment: stores complete; sh3.exe zeroes the gauges through eax (shared with the rep stosd) and reuses eax=0 as the copy-loop index. | Zero the gauges through the same zero as the memset (one `int`/`float` zero source), then the copy loop with an index that starts from that zero. |
| gameinfo | 0x4e25f0 | UpdateRenownInPatrol | 202 (+1) | 1547/1554 | x87 | fxch/fadd st(1) order of the m_32 bonus block. 12 forms (pass 6); ordinal sweep: not a tie. | `(float)` cast on the bonus sub-product; renown through a reference. |
| gameinfo | 0x4e3290 | EvolvePlayerRank | 186 (+7) | 252/254 | sched | Branch layout: the patrol=0 else-block is out of line in sh3.exe. | Invert the condition / put the else-block first (jump-threading form as in LoadScene, pass 10). |
| gameinfo | 0x4e3a30 | LoadCrewHeads | 965 (+50) | 1375/1408 | regalloc | Logic complete; sh3.exe keeps chdir in ebx and re-reads officer. | Access officer through a local pointer re-read per use; import-caching rules (recipes item 1). |
| gameinfo | 0x4e3fb0 | LoadMission | 0 | 456/456 | **MATCH (pass 12)** | `CMission *m = mission;` copy used for every call: mission then gets edi and the date esi as in sh3.exe. Any extra *initialized* local flips the same tie (an uninitialized one does not); codegen-recipes #20. | - |
| gameinfo | 0x4e41f0 | CGameInfoMsg ctor | 9 | 103/103 | sched | Store order: m_owner before `m_Flags |= 0x104`. | Reference trick for m_Flags, or statement swap. |
| gameinfo | 0x4e4460 | ~CGameInfo | **0 (MATCH)** | 304/304 | - | Matches now although the comment still says "needs header fixes". | Promote STUB -> FUNCTION (not done: documentation-only pass). |
| gameinfo | 0x4ff730 | SetDatesForCareer | 1 | 2784/2784 | regalloc | base/index order of the lea for m_patrolArea's source (patrol offset reused from a spill slot). 14 + 9 forms (pass 5/8); ordinal sweep: not a tie. | Low odds; static-global trick on the source array. |
| gameinfo | 0x500210 | CGameInfo::OnEvent | 317 (+6) | 382/386 | regalloc | Logic complete; sh3.exe keeps the event in edx and `this` in esi. | Cast the event pointer once into a typed local at the top. |
| gameinfo | 0x4e4940 | SaveCareerSection | 6788 (+274) | 10038/10054 | regalloc | Per-loop counters: identical up to +0x68c (pass 6); then flotilla address operand order (`edi+offset` first) and 16 B short. 11 forms (pass 7); ordinal sweep: not a tie; body rechecked pass 10. | Find the missing 16 B in the tail (diff listing past +0x68c). |
| gameinfo | 0x4e8510 | EvolveCrewExperience | 305 (+4) | 401/396 | regalloc | Logic complete; patrol pointer in ecx, esi/edi/ebx popped early in sh3.exe. | Early `return` structure (pops early = early exit path). |
| gameinfo | 0x4e86a0 | PlayerAwardMedals | 1847 (+17) | 2070/2022 | regalloc | Patrol count in ebx; scaled last*0x174 index of the medal stores (cl unroll idiom, pass 3). 48 B long. | Prevent the unroll/scaling (non-constant trip count or pointer IV). |
| gameinfo | 0x4eb490 | ReadCareerFile | 35 | 9699/9699 | slots | Spill slots [esp+10h]/[esp+18h] swapped in the flotilla..ALB loops. 14 forms (pass 5); per-loop counters do not help (pass 6); ordinal sweep: not a tie. | Declaration order of the two strength-reduced values. |
| gameinfo | 0x4eece0 | ResetCareerRecord | 1028 (+14) | 1361/1373 | regalloc | Stores complete; m_3cc/m_420 addressed with a scaled idx*0x174 index, 0 kept in ebx. | Constant-trip unroll idiom (pass 3): check loop bounds 10..15. |
| gameinfo | 0x4f0c60 | CGameInfo::Init | 22578 (+1528) | 30584/32392 | regalloc | Same 628-call sequence as the original (pass 9; not an inlining problem). `this` in ebx; sprintf `call [imp]` at the first 17 sites and cached in esi only from 0x4f39a0; frame 0x15d0 vs 0x1588. | Split register pressure: the first 17 sprintf sites may be in a separate inlined helper; extra 0x48 B of locals in the original. |
| gameinfo | 0x4f91d0 | CheckDamageStatus | 1056 (+29) | 1567/1506 | regalloc | Ours unrolls the 44-item loop 4x; counter slots differ; node not reloaded at the loop head. ~8 loop forms (pass 6); ordinal sweep: not a tie. | Node through a volatile-free reload (`node = m_list[i]` at loop top via reference). |
| gameinfo | 0x4f97c0 | CheckDamageReports | 0 | 2220/2220 | **MATCH (pass 15)** | Every report through the static forceinline `DatedCrewReport(this, sim, str, cat, msg, date, time)` (as UpdateReports): its value parameters and `gi` make cl reload date/time and spill `this` per report, exactly like sh3.exe. The DATED_REPORT macro gave a merged, shorter body (316 B short). | - |
| gameinfo | 0x4fa070 | CheckHullReports | 0 | ~1192/1192 | **MATCH (pass 15)** | Same fix as CheckDamageReports: the seven written-out report blocks became `DatedCrewReport(...)` calls (forward declaration above CheckDamageReports). | - |
| gameinfo | 0x4fa5c0 | UpdateMonitoring | 0 | 792/792 | **MATCH (pass 13)** | Not register allocation: two logic errors (`*msg = a3 + 4` when CheckShipsInRange fails; `*msg > 0x3d` in the damage test) plus the TakeAlarmFlags branch order (`if (!TakeAlarmFlags()) {..} else ..`) and TakeAlarmFlags returning bool (gameinfo.h, Menu agent; one-expression body keeps 0x4efd20 matching). | - |
| gameinfo | 0x4efd50 | CheckContactsInRange | 208 (+4) | 298/303 | sched | Branch layout of the side test (constant 1 kept in ebx). | Invert the side test; ternary form. |
| gameinfo | 0x4eff70 | ComputeCrewQualification | 10 | 698/698 | slots | sh3.exe shares the this-spill with date and idx with time. | Narrow scopes of date/time (block-local declarations). |
| gameinfo | 0x4fb150 | CheckDepthReports | 543 (+17) | 697/741 | inline | CrewReport inline expansion differs (value re-read, frame +4). 44 B short. | CrewReport body/size (same /Ob1 budget effects as Serialize). |
| gameinfo | 0x4fb440 | CGameInfo::Serialize | 10270 (+124) | 11104/10592 | inline | /Ob1 budget: our WriteInt still inlined at the 7 m_tubeCounts sites (target RRR S B RRRRR (WR)x20). ~60 helper-size combinations (pass 9), 7+3 helper body forms and forceinline variants (pass 7); closest 10753 B (W cut exact, R one early); then regalloc (4 in ebx, counter in edi). | Recover the original helper shapes (WriteInt/ReadInt) from other callers of 0x429230/0x409430. |
| scene | 0x4d6dd0 | CGameSim::SetupSky | 101 (+1) | 957/957 | sched | ColorToQuat IAT load and default fog block ordering. Ordinal sweep: not a tie (pass 8); 3 attempts (pass 10). | Static-global trick (pass 11) on the fog globals. |
| scene | 0x4d90f0 | CGameSim::DrawMuseum | 1966 (+143 reloc) | 2748/2833 | recon/frame | Measured 2026-10-28: bound to `DrawMuseum` without a marker (current binder). Similarity 28%; ours is 85 bytes shorter (pass 10: frame 0x10 smaller), so most diffs are the shift. | Find the missing ~85 bytes (statement/locals that need the extra 0x10 frame), then compare again. |
| scene | 0x4d9eb0 | CGameSim::Message | 11 | 724/724 | sched | Case 11: float stored after `pop edi` in sh3.exe. 7 forms (pass 8); ordinal sweep: not a tie. | Static-global trick if the target is a global. |
| scene | 0x4da190 | CSceneLoader::Answer | 1249 (+66 reloc) | 2476/~2.5 KB | recon | Measured 2026-10-28: bound to `Answer` without a marker (current binder). Similarity 50%. | Fix the exact original end first (int3 padding), then align the chunk-type cases from the top. |

**Summary (59 STUBs, 58 DIFF).** Per TU: gameinfo 23, Terrain 6, Sea 5, Locations 4, TerUtils 4, WaterObject 4, scene 4,
TerrainMaps 3, SunHalo 2, font 2, Env 1, GameInfoSensor 1, ConfigureMan 0. Categories: regalloc 28, x87 10, sched 9,
slots 5, binder 3, inline 2, recon 1, plus ~CGameInfo (matches; only its annotation needs promoting). Small (<= 11 B)
near-misses: Gauss 3, SetDatesForCareer 1, SeaFoam Update 7, AddForestObjects 7, TerrainMaps ctor 7, SetupShaders 6,
Render 8, Clone 5, CGameInfoMsg ctor 9, ComputeCrewQualification 10, Message 11. All the swept ones are not ordinal ties.

Pass 12 (piece A, 2026-11-03, codegen-recipes #20 calibration): GameInfoSensor 35 -> 36/36 (Clone), gameinfo
134 -> 135/156 (LoadMission). The "extra initialized local" lever (it flips LoadMission's esi/edi tie) was also
tried on SetDatesForCareer, OnEvent, EvolveCrewExperience and UpdateMonitoring: no effect (1/2/3 dead locals).
Those are not pure ties.

Pass 13 (piece A, 2026-11-03): trials now run on private snapshot copies only (E:\SH3\build\ra\snapvar.py: sh3match
with SRC_ROOT/BUILD_ROOT pointed at the copy, reports to build\ra\rep, other TUs' progress read from re\progress;
code bytes are exact, a header `__FILE__` relocation may show as a reloc error only). No new matches:
* TerUtils AddPolarIce 0x5074b0: not a register-rank case. sh3.exe forms the store address as
  (m_sizeX*y + m_data) + x after the RandomUnit() call (`imul edx,esi; add edx,[ebp+18h]; mov [edx+ebx],cl`), ours
  (m_sizeX*y + x) + m_data with m_data preloaded (2 bytes longer per loop). All 13 spellings give identical code:
  `tile->m_data[..]`, `(row)[x]`, operand orders, an int/pointer-first sum, a row pointer local, an offset local,
  value local, char cast. Snapshot-only header variants: `unsigned char *m_data` does not compile, and
  `unsigned int` sizes make it worse (157).
* gameinfo UpdateMonitoring 0x4fa5c0: `int &m = *msg` and an `int *pm = msg` local give no effect (400/404 B).
  The original merges the `*msg` stores, which is structural and needs a store-once rewrite.

Pass 13, continued: gameinfo 135 -> 136/156: UpdateMonitoring 0x4fa5c0 MATCH. The "register allocation" label was wrong: comparing the original's block layout showed two logic errors (see its row). Lesson for the remaining regalloc rows: check the original's branch targets and constants before tuning registers. CTerrainSector ctor: an extra initialized local does not flip the zero/EngAlloc pair. TerrainMaps ReadRaw: the original keeps no zero register at all (immediate 0 stores, 0xc frame), so it is a body difference.

Pass 15 (piece A, 2026-11-03): gameinfo 137 -> 139/156 (CheckDamageReports, CheckHullReports; see their rows).
Idiom: when sh3.exe reloads the same locals (date/time) and spills `this` at the start of each repeated block,
the blocks are calls of a forceinline helper with VALUE parameters (each inlined copy gets its own parameter
copies). The written-out blocks or a macro let cl share the values and merge the tails. Unit tests pass.


* 2026-11-03 (uncovered-functions pass): Locations.cpp 0x50b700 is the std::_Tree_nod<map<int, CMineItem*>>::_Node constructor, already emitted by the TU; now annotated (MATCH, end of file).

Literal scan (2026-11-04, re/archive/tools/literal_scan.py over all 13 game TUs): 15 suspects in STUBs, none in MATCHes.
Fixed (counts unchanged, all still STUBs):
* scene CSceneLoader::Answer 0x4da190: the CLONE warning lost its "(WARNING)" suffix (real behaviour bug in the text).
* Locations CNets::Load 0x50c6c0: divides by the float 86.3f widened (1/86.30000305), not by the double 86.3
  (NET_SEGMENT_LEN_D is now ((double)NET_SEGMENT_LEN)).
* Sea CSeaWaves::Gauss 0x504800: the original's doubles are 0.9999900000002526 and 6.283175005188241, not
  0.99999 / 6.283175 (written as the exact values).
* SunHalo Render 0x503940 and WaterObject ctor 0x501870: cl had folded constant products (0.4f*0.466308f,
  0.015625f*255.0f); a (float) cast keeps 0.4f and 255.0f separate as in sh3.exe.
* WaterObject Render 0x503400: the radius factor is 0x400851eb (2.12999988f), one ulp below 2.13f.
Not real: TerUtils GetHeight (200.0/0.005 flagged "unreferenced", but the original uses both; the scan range
stops early); SunHalo Update +0x329 0.9f ("unreferenced", weak evidence, not resolved).

Pass 16 (piece A, 2026-11-04): no new matches.
* L gameinfo LoadCrewHeads 0x4e3a30: logic and literals checked (literal scan clean). sh3.exe caches the chdir
  import in ebx before the officer test and merges the two first chdir calls (`push A / jmp / push B / call ebx`).
  It also keeps `officer` out of a register, while ours keeps it in bl. `chdir(officer ? A : B)` gives a
  different form (`mov eax, A/B; push eax`), so it is not the original either: 961 bytes.
* L Sea CSeaWaves::Gauss 0x504800 (3 bytes, after the exact-constant fix): only `pop esi` vs `fxch` order differs;
  `c * r`, inlined sqrt (both orders), `-2.0f * l` and a double -2.0 make no difference.

Pass 17 (piece A, 2026-11-04, codegen-recipes #29 lens: a "+1 reference" calibration means a real reference
difference). Checked the pass 12-16 matches and STUBs for steering constructs:
* gameinfo LoadMission 0x4e3fb0: the only one. `CMission *m = mission;` (an extra initialized local) flips the
  esi/edi tie; now marked `// FITTED` in place. Without it (snapshot): ours keeps `mission` in esi and the
  date in edi; sh3.exe has the date in esi and `mission` in edi, and computes case 0's date with ebx (`this`,
  dead on that path) for the month. No reference difference found in the time box: every case reads the
  mission through the parameter, and the date/dateFrom/dateTo/time uses are as in the listing. Open.
* Clone (GameInfoSensor), CheckDamageReports/CheckHullReports (DatedCrewReport helper), EvolveCrewExperience,
  UpdateMonitoring: structural source facts, not calibrations. No "+1" STUB calibrations are recorded for
  piece A (the pass 12 lever had no effect on SetDatesForCareer, OnEvent, EvolveCrewExperience,
  UpdateMonitoring and was not kept there).

## 2026-11-10 sweep (helper hB)
Counts: Terrain 32 -> 35/38, gameinfo 139 -> 140/156; others unchanged. sh3recheck: 0 losses.
* Terrain Render 0x50a3f0 MATCH: `double z = proj->z; c[2][3] = z * tr->t[2] + proj->w;` (a double local loads z first;
  the operand order of the float product could not be steered otherwise; item 32 family). Casts to double on either
  factor, `proj->w + ..`, and the double also feeding ScaleVector do not match.
* Terrain AddForestObjects 0x508470 MATCH: `double x = m_originX + SECTOR_SIZE / 2; x += forest->local.t[0] * 10.0f;`
  (same for z): the faddp is then scheduled before the push of 360.0 as in sh3.exe. Operand swaps, (double)/(float)
  casts and an angle local do not.
* Terrain EditLocations 0x50a1d0 MATCH (FITTED, both marked): the kept `fmul 1.0` is `* 10.0f * 0.1f` (item 36;
  248 -> 100 bytes); the trash loop test is `for (sObject **pc = &sector->child; *pc; )` so the child is re-read for
  `obj` (item 5; `*&sector->child` and casts are CSE'd).
* gameinfo ComputeCrewQualification 0x4eff70 MATCH: `long date, time;` declared in the `if ((float)days > 0.0f)` block
  (line kept; frame slots then shared as in sh3.exe). Moving group/idx into the loop too also matches; group/idx alone,
  or a declaration swap, does not.
* Dead ends: TerrainMaps ctor 0x506b60 (buffer local, reference, memset operand order/forms, operator new: 7 B);
  Sea Gauss 0x504800 (double u1/l/c, logf, one-expression forms: 3 B); CSeaFoam::Update `static g_seaFoam_d9` moves .bss
  (reloc errors), not usable; CGameInfoMsg ctor 0x4e41f0 (statement swap, m_owner in the init list, references to
  m_Flags/m_owner, `m_Flags = m_Flags | ..`: 9 B, item 2 shape).

## 2026-11-10 second sweep (helper hB2)
gameinfo 140 -> 141/156; other game TUs unchanged. sh3recheck over the 13 game TUs: 0 losses. No logic changes.
* CGameInfoMsg ctor 0x4e41f0 MATCH (FITTED): `m_owner = owner; unsigned short *flags = &m_Flags; *flags |= 0x104;` (the
  owner store first and the flag update through a pointer; with the plain member the RMW is scheduled first in every order).
  `m_Flags |= 0x100; m_Flags |= 4;`, the pointer form with the flags first, `this->`: no.
* Dead ends (do not repeat):
  * SetDatesForCareer 0x4ff730 (1 B, `lea ecx,[ecx+eax+0x64]` vs `[eax+ecx+0x64]` of the m_patrolArea strcpy source):
    `(m_patrols[career] + idx)->`, `idx + ..`, SPatrol* locals, `&..m_064[0]`, casts, a career copy: identical code.
  * WaterObject SetupShaders 0x5022c0 (6 B): not ordinal-sensitive (flat 64-residue sweep); m_14 store first, CSeaFoam*
    local, err re-read in each arm, `&c[2][0]`: no.
  * Sea CSeaFoam::Update 0x505240 (7 B) and Gauss 0x504800 (3 B): flat ordinal sweep; index/pointer locals for the
    neighbour reads, `c[0][0]`/`v[x][0]` forms: no.
  * scene CGameSim::Message 0x4d9eb0 (11 B, case 11 epilogue: the original pops edi before the fstp): float local, union,
    pointer, other argument slots, one-expression return: no.
  * Env GetType 0x50b020: every form tried (w local removed/moved, row*w local, double fz, index local) gives identical code.
  * TerUtils GetHeight 0x507f70: declaration order, pointer forms, no tile local: the frame stays 4 bytes larger.
  * Locations CMineItem::Place 0x50b740: minDepth stays on the x87 stack for every order/split of the depthRange line.
  * TerrainMaps ctor 0x506b60: a size local (either order) changes nothing; `char **pb = &m_buffer` and moving
    `s_pTiles = tiles` are worse.

## 2026-11-10 third sweep (helper hB3)
No game TU changed (all game sources hash-identical to their state before the sweep). Dead ends (do not repeat):
* SetDatesForCareer 0x4ff730 (1 B, `lea ecx,[ecx+eax+0x64]`): `idx[m_patrols[career]]`, `.m_064 + 0`,
  `(*(m_patrols + career))[idx]`, using strcpy's return value: identical code.
* Sea Gauss 0x504800 (3 B, pop esi / fxch): `l` without initialiser, a result local, a double r / double c copy, logf/sqrtf,
  reusing r or u1 for the log, inline helpers for the radius (by value), for cos, for the whole Box-Muller step, an angle
  local, no (float) cast on either Rand01 product: 3-46 B, never 0.
* WaterObject SetupShaders 0x5022c0 (6 B): err as `((char **)m_program)[13]`, through `sVertexProgram *&` or `**` (before or
  after Enable), `this->m_program`; the c12 block without the scroll/tz/tx locals (45 B), a CSeaFoam* local, scroll read
  last: no.
* TerrainMaps ctor 0x506b60 (7 B, `mov [esi+0x9c],edi` before `xor eax,eax`): `memset(m_buffer = new char[..], ..)`, a
  `char *b` local stored before/after the memset, `m_buffer = (char *)memset(..)`, inline clear helpers (void*/char*&/w,h
  parameters), an inline allocator: no; a 16-point typedef ordinal sweep is flat.
* scene CGameSim::Message 0x4d9eb0 case 11 (11 B): inline `SceneFloatBits(float)` (int / unsigned with a local),
  `SceneSetF(&p1, ..)`, a float local read through a pointer, an int result local, `float &f = *(float *)&p1`, msg's slot:
  no.
* scene SetupSky 0x4d6dd0 (101 B; sh3.exe stores fogAbove.start before `mov eax, 1.0f` and puts `lea ecx, m_water` right
  before the last store of the else block): a move-one search over the else block's 15 statements (two rounds) reaches 36
  only by moving fogAbove.end to the end, which is not sh3.exe's store order; not kept.
* gameinfo EvolvePlayerRank 0x4e3290 (sh3.exe: `patrol = 0` on an out-of-line else edge, two separate tests of inCareer):
  every if/else, ternary, goto or inline-helper form of the patrol/career setup either keeps the zero before the test (base)
  or jump-threads the two tests into one (200 B).
* gameinfo ReadCareerFile 0x4eb490 (35 B: two spill slots swapped, [esp+0x10]/[esp+0x18] and 0x1c/0x24): a separate loop
  counter for the flotilla loop: no change (the slots are spilled IVs, item 50).
* Env GetType 0x50b020: inline cell helper, the int expressions stored back into x/z: 87 B (worse).
* The "redundant parentheses" lever that matched three menucontrols functions (menubase TU map) finds no candidate in the
  non-matching gameinfo/Env/Sea/WaterObject/TerUtils/Terrain/SunHalo/ConfigureMan functions; tried and no change in
  Locations AddLine, font Render, TerrainMaps ReadData.

## 2026-11-10 fifth sweep (helper hB5): rebuilds from the binary
* TerUtils BezierPatch 0x5070f0 **MATCH** (528 bytes -> 0; TerUtils 16 -> 17/20; unit tests 30/30): tan/ret/col as separate
  scalars (sh3.exe's slots are non-contiguous and ret0..3's are reused for i, (float)n, j, r), rows `c.z*t3 + c.y*t2 +
  c.x*t + c.w`, inner loop `float s2 = s*s; float s3 = s2*s;` (genuine float-order fix: the old `row.y*s*s` rounded
  differently), FITTED: p[1] as `((c1.y*t2 + c1.z*t3) + c1.x*t) + c1.w` (item 15) and `for (..; j++, k++)` with `out[k]`.
* TerrainMaps ReadData 0x506330 (821 -> 810, sim 4% -> 7%): `*outX = (left - col0 * 200) * step / 200;` (sh3.exe:
  `imul eax,ebp,200 / sub`, no idiv; same value). The rest matches statement by statement; register/slot assignment left.
  Dead ends: `top - top/200*200` (852; sh3.exe computes top/200 twice, cl CSEs), `%`, `200*(x/200)`, inline Frac/row
  helpers, quotient local, clamps as ifs, `const int&` TMax/TMin (861).
* TerrainMaps ReadRaw 0x506080 (409, unchanged): sh3.exe has no zero register (ebp pushed only around the loops); ours
  caches 0 for `j = 0` and `ay = 0`. Slots: sh3.exe y1 in top's, line in left's, ay in right's, j in outX's, dst in outY's.
  Dead ends: `char *dst = buf`, separate `*outY = 0; *outX = 0;`, `if (h > 0)`, ay declared earlier, `dst += w` in the
  loop header.
* TerUtils UpsampleHeights 0x507670 (837, unchanged): logic matches. Lead: the y/x loops are `w = n+4; if (w <= 3) skip;
  count = w-3` down-counters; `for (y = 3; y < n + 4; y++)` with shifted indices gives that bound shape (834, not kept);
  the 16-element ctrl copy is unrolled r0[c], r1[c], r2[c], r3[c] with four row IVs. Dead ends: `y + 3 < n + 4`, 16
  explicit copies (935/971), nested copy loop (882), independent r1..r3 (911).
* GameInfoSensor emission order: see Menu/TU_MAP.md "fifth sweep (caller)" (TObjectCreator members first in sh3.exe).

## 2026-11-10 sixth sweep (caller)
No game source changed (variants run on the real files with a scratch report dir, restored and hash-checked).
* Env GetType 0x50b020 (18, unchanged; "the first fmul 0.001 before the m_dimX load", an int op one slot off in the x87
  chain, codegen-recipes item 56's case): the redundant-cast lever does not move it. `(float)(.. * fz)` around the inner
  product of row or col or both, `(float)` around the whole row/col expression, `(float)(10800000 - z)`,
  `(float)(x + 21600000)`, `(float)((float)(m_dimY / 180) * 0.001)` and the col twin, `0.001f`: all 18, identical code.
* TerUtils UpsampleHeights 0x507670 (837): hB5's lead `for (y = 3; y < n + 4; y++)` (and x) with shifted indices gives
  834 (also with `&src[..]` for r0); a shared `int w = n + 4;` bound gives 821 but costs another TerUtils MATCH (16/20), so
  not kept. sh3.exe's loop preheader keeps four row pointers in frame slots (src + (2..5)*stride + 2, one biased by +2
  floats), strength-reduced; ours differ in register/slot assignment.
* GameInfoSensor emission order: Menu/TU_MAP.md "sixth sweep" (SaveMsgs, same TObjectCreator question).

## 2026-11-10 seventh sweep (helper hB7)
gameinfo 141 -> 143/156 annotated (progress MATCH set 140 -> 142: CheckContactsInRange 0x4efd50, OnEvent 0x500210); other game
TUs unchanged. sh3recheck game: 0 losses; full sh3recheck (gameinfo.h changed): see the caller's report. gameinfo unit tests pass.
* **Logic fix, CrewReport (inline, used by CheckDepthReports):** sh3.exe's `text[0]` / IsCrewSlotFilled tests jump past the
  `*pFlag` store and QueueMessage (CheckDepthReports 0x4fb217/0x4fb224 -> 0x4fb28e SetTimeCompr); the old body stored the flag and
  queued the message always. Rebuilt (FITTED): `const bool &value` (sh3.exe re-reads the member after GetDateTimeFromSystemTime;
  gameinfo.h declaration changed), and the entry is an inner `static __forceinline CrewReportEntry(gi, sim, strId, cat, pFlag, msg,
  long d, bool v, long t)` with `char text[256]` (frame 0x114; the parameter order d, v, t picks date spilled / time in ebx / the
  flag in a temp slot). CheckDepthReports 543 -> 2 bytes (still STUB: the two `m_1feace = m_1feacf` tail copies are swapped;
  nested ifs / an explicit return do not move them). Its flags are the plain comparisons (`m_1feacd = depth < -15.0f;`): sh3.exe
  stores `mov eax,1` / `xor eax,eax`, the `? true : false` form gave `mov bl,1`.
* **Logic fix, OnEvent 0x500210 MATCH:** the kill report queues its crew message only with the log entry (sh3.exe 0x500310/0x50031f
  jump past QueueMessage). It is `{ long date, time; GetDateTimeFromSystemTime(..); DatedCrewReport(this, m_sim, 0x255, 2, 0, date,
  time); }` (forward declaration on the blank line above OnEvent) with `int side = ..., mine = m_side;` (side read first). The fixed
  CrewReport does not give it (207 bytes).
* **IsPeriscopeDepth 0x4e21d0 returns bool** (`return depth > -1.2f;`; gameinfo.h): CheckContactsInRange tests it with `test
  al,al`. The comparison form keeps the callee's `mov eax,1` / `xor eax,eax` (an `if .. return 1` bool body gives `mov al,1`).
* **CheckContactsInRange 0x4efd50 MATCH (FITTED):** `(m_side == 2 && side == 1) || (m_side != 2 && m_side == 1 && side == 2)`: sh3.exe
  jumps from the failed `side == 1` test straight to the next contact. Ternary forms (`m_side == 2 ? side == 1 : ..`) are worse (228).
* ResetPatrolState 0x4e10e0 326 -> 99 (STUB): the gauge loop is `memset(g_gaugeRecord, 0, 8 * sizeof(float))` (item 17: the `xor eax,eax`
  shared with the following rep stosd). Left: cl schedules the memset above the m_*/g_lastHull stores, and m_reported's zero is a new
  ecx (sh3.exe stores the shared eax). memset of m_reported (xor ecx / lea), `= 0`, declaration moves, a pointer local: no.
* Dead ends this sweep (do not repeat): SetDatesForCareer 0x4ff730 (nothing new tried beyond reading: the lea's base is the
  m_patrols pointer in sh3.exe, the spilled offset in ours); Sea Gauss 0x504800, TerrainMaps ctor 0x506b60, WaterObject SetupShaders
  0x5022c0: re-read only, no new lever (the item 57 inline-new temp does not apply to TerrainMaps: its `new char[]` already is the
  inline operator).

## 2026-11-10 eighth sweep (caller)
* **Locations 0x50c090 annotated, MATCH** (47 bytes; Locations 39 -> 40/44 in sh3recheck terms). It is the compiler-generated
  `std::out_of_range` copy constructor (`exception(const&)` import 0x51d6b4, vptr logic_error 0x5250b0, `basic_string(const&)`
  import 0x51d614 at +0xc, vptr 0x531d2c = out_of_range's). Our object already emits it (throw info of the TU's out_of_range);
  the old comment line (sh3match would bind length_error's byte-identical copy) is now the annotation, and sh3match's
  foreign-owner rule (length_error's copy ctor is PageNetLobby's 0x481660) binds the right symbol. No source code written.
* **sh3.exe 0x5175e0-0x518100 is library code, not game source** (nothing to write): `libsyms.locate` with VC7.1 msvcrt.lib
  (netsdk11) and atls.lib (vs2003) plus the linker thunk runs covers all but 216 bytes; msvcrt's static objects 0x5175e0-0x517c18
  (`_onexit`/`_atexit`, `_WinMainCRTStartup`, `__ftol2`, `__alloca_probe`, `type_info`'s `??_E`, `__alldiv`, `__allmul`,
  `__setdefaultprecision`, `__SEH_prolog`/`_epilog`, `__ArrayUnwind`, ``eh vector destructor iterator'``), atls.lib
  0x517c18-0x517f64 (CSimpleArray::RemoveAll, CComCriticalSection, `_ATL_BASE_MODULE70`, CAtlBaseModule ctor/dtor/GetHInstanceAt,
  CWin32Heap, CAtlStringMgr), thunks to 0x5180f6. The 216 uncovered bytes are CRT too: `_onexit` 0x5175e6 (38), the two
  `_initterm`-style RTC walkers over 0x53315c / 0x533164 (`_RTC_Initialize`/`_RTC_Terminate`, 0x517a56-0x517ade, SEH
  frames), `_matherr` (`xor eax,eax; ret`) and two CWin32Heap members found more than once by the unique-match rule. The relink
  layout already pulls these members (STATIC_TRIGGERS, atls.lib). Scratch: build/sw8/gapcov.py (removed).

## 2026-11-11 gibig pass (the four large gameinfo functions, then smaller DIFFs)
gameinfo 143 -> **144/156** (ResetCareerRecord 0x4eece0 MATCH, 1373 bytes); PlayerAwardMedals 0x4e86a0 1855 -> 9 positional
bytes at the original size (2022). sh3recheck gameinfo: 0 losses; gameinfo unit tests pass; no header changed. No logic changes
(both rebuilds keep the behaviour; evidence below). codegen-recipes item 66.
* **ResetCareerRecord (rebuilt from sh3.exe):** m_3cc[] and m_420[] are stored through `idx*0x174` (a dword index), i.e. loops:
  `for (i = 0; i < 7/10/2 ..) m_3cc[i] = -1` (Z01..S03, upgrades, ALB/TAR) and `for (i < 10) { m_420[i] = -1; g_PlayerMedals[i] = -1; }`.
  m_448[0..6] stay explicit (byte form in sh3.exe). 10/9 or 9/10 splits match too; 7/10/2 follows the key tables.
* **PlayerAwardMedals (rebuilt):** the first loop resets m_420[0..6] only (7 stores at 0x4e86da..); m_420[7]/[8]/[9] = -1 at the
  head of each block (0x4e88a2, 0x4e89dc, 0x4e8bc8); medals 4..10 are a loop of 7 (`4 + i`); the block loops run to `last + 1`
  (`inc ebx` of the dec'd m_curPatrol; `i <= last` gives other code); tests `nFlag >= 3` (`cmp edx,3 / jl`), `>= 2`, `>= 4`; the
  block 8/9 loop bodies are flat `if (m_2898 && ..)` pairs (sh3.exe re-tests the byte: `test cl,cl`). FITTED: block 7 counts with
  nFull/nIntact (its memory counter shares nIntact's slot). Left: [esp+20h]/[esp+24h] swapped (last*0x174 temp vs the spilled
  unroll count); `i <= 6` in the medal loop gives 8 bytes (not kept); flat 0..63 typedef sweep in front of the function.
* **Init 0x4f0c60 (measured, not changed):** the body is faithful (same 628 calls). Frame map (a scratch mapper over the /FAsc
  listing: per object, the original's displacement deltas of aligned instructions): our `sec` maps to three sh3.exe slots and
  `key` to four, by region: careers loop sec +68 / key +168, patrols loop sec +168 (64 bytes) / key +232, Flotilla..basic key +116,
  SUBMARINE loop on sec +116 / key +84 (<= 32 bytes). So the original has several buffers (or inlined helpers with their own
  locals; codegen-recipes item 64). Per-loop `char sec[..], key[..]` declarations give each object one delta, but cl then packs
  them higher than sh3.exe (frame too large by 96-104 with 100/64-byte guesses); not kept. Next lever: fit the sizes with the
  mapper (careers sec 100, patrols sec 64, late key 32) and the upgrades/aircraft/merchants initialised arrays (sh3.exe +268..).
* **Dead ends (do not repeat):** SaveCareerSection 0x4e4940 flotilla loop (sh3.exe `lea ecx,[edi+iv]` before the career base load,
  ours `add iv,edi` after): value locals, `const int&`, pointer/array/byte-sum casts, `(*ini).`, `(m_careers[c] + idx)->`: identical
  code. ReadCareerFile 0x4eb490 (flotilla counter / offset IV slots reversed): separate fl/e0 counters, sharing the flotilla counter
  with each of the 13 later loops: identical; +-1 calibration moves other code. CheckDepthReports 0x4fb150 (tail copies): 7 if/else,
  early-return and operand forms. EvolvePlayerRank 0x4e3290: if/else, ternary, goto, reference and career-form combinations (11).
  UpdateRenownInPatrol 0x4e25f0: 15 `renown`/`m_41c` forms and a double bonus (identical; the m_31 block has the same source and
  sh3.exe's m_32 block another schedule). CheckDamageStatus 0x4f91d0: 6 forms of the 44 loop (still unrolled 4x), 5 reload forms
  of the child pointer (sh3.exe reloads `z->m_zone->m_children[i]`; ours CSEs it in every form). ResetPatrolState 0x4e10e0: sized
  extern arrays, reference store, memset/chain/explicit forms of m_reported.
* Scratch tools of the pass (E:\SH3\build\gibig, removed): pinned variant runner, frame mapper (listing object -> sh3.exe slot
  deltas per code region), listing-offset -> source-line mapper.

## 2026-11-11 ninth sweep (helper hA9)
No game source change (game TUs unchanged; lib/include/TVector.h's TVector(long) store order changed for Mission, full
sh3recheck 0 losses; game unit tests pass). Dead ends (do not repeat):
* WaterObject Render 0x503400 (174): FastInvSqrt/FastRcp as `*(int *)&x = ..; return x;` (208), as `int i = ..; return
  *(float *)&i;` (197), with the Rcp * InvSqrt order (414): dist2 keeps its frame home in all of them.

## 2026-11-11 gi2 pass (Init frame, then PlayerAwardMedals)
gameinfo stays 144/156 (no new MATCH). **Init 0x4f0c60: 30,584 -> 32,392 bytes (= the original size), frame 0x1588 -> 0x15d0
(= the original's), sh3match byte diffs 22,578 -> 13,382, similarity 0.262 -> 0.587**; every stack buffer at its sh3.exe slot
(frame_map: the arrays all `=`). **PlayerAwardMedals 0x4e86a0 9 -> 2 bytes.** No logic changes (all forms keep the behaviour;
evidence below). sh3recheck gameinfo + GameInfoSensor: 0 losses after each kept step; gameinfo.h unchanged; gameinfo and
GameInfoSensor unit tests pass. codegen-recipes item 69.
* **Why ours was 1,808 bytes short (missing code, found block by block with anchor strings):** the careers and patrols loops
  went through `SCareer &rec` / `SPatrol &p` locals; sh3.exe reloads `m_careers[career]` (`mov ecx,[ebx+esi*4+0x1d9b28]`) and
  `m_patrols[career]` before every store, i.e. the source indexes `m_careers[career][n].field` at each use (the calls may change
  the member pointer). The same for the careers else-arm (`m_careers[career][0]`), the EQUIP/SPECIAL loops (`m_equip[e]`,
  `m_special[sp]`: sh3.exe `imul edi,0x3708; add edi,ebx` and `[edi+0x2029b0]`), SUBMARINE_AMMO (`g_subAmmoCfg[t]`),
  TORPEDO_TYPE and AMMO_TYPE. Further code the original has: the warships copy is 14 statements (unrolled ecx/edx pairs at
  0x4f42cb, not a loop), the E01/E02 strings go through `m_e0[i]` (sh3.exe strength-reduces `+0x100` / `cmp 0x200`; no ternary),
  m_flotillasByYear's rows are `[0] = -1` plus a 10-entry inner loop (unrolled at 0x4f517e; ours had one 110-dword `rep stosd`),
  and the AMMO_TYPE AP/HE/AA/SS fields are if/else with a `mov [edi+x],0` per else-arm (the ternary shared one `xor eax,eax`).
* **Frame (sh3.exe slots, offsets from the bottom of the 0x15d0 area):** scalars 0..0x2c; careers section 0x30 (<= 16 bytes);
  late key 0x40 (<= 32); flotilla/basic key = late section 0x60 (52, ONE variable); careers key / patrols section 0x94 (36);
  subkey 0xb8 (28); careers guns[7][5] / patrols key 0xd4 (36); tmpCareers/tmpPatrols/upgrades/aircraft/upgrades 0xf8; CheckIndex
  msg / warships / months 0x2f0; extras 0x36c; guns[7][4] 0x378; sides 0x394; merchants 0x3d0; medal section 0x49c (<= 52);
  damage 0x4d0; Nivel/RankLevel key 0xd68 (52); text 0xd9c; Careers/Patrols.cfg path 0xdd0; playersettings path 0x11d0.
  Source (FITTED names and sizes): function scope `cfgPath[1024]`, `sec[16]`, `str[52]`, `key[31]`, `name[52]`, `subkey[28]`,
  `guns[7][4]`, `sides[3][20]`, `section[50]`; a careers block with its own `key[36]`; a patrols block with `sec[36]`, `key[32]`,
  `int career` and tmpPatrols. Sizes: 31 (not 32) puts the late key below `name` (density tie); section 50 puts it below damage.
* **Packer model used for the design (probes build/gi2/probe, removed):** escaped arrays (passed to calls) are live over their
  whole declaring scope (function scope = whole function); objects of disjoint scopes share a base when sizes are within 2x;
  objects are taken in ascending size; a joining object takes the compatible slot with the largest size <= its own (else the
  smallest larger one); slots are laid out by summed reference density. It predicted our compiles; the original's memberships
  then forced the one-variable flotilla key / late section and the function-scope guns/sides/section.
* **Scalars:** per-loop `for (int i/j/k` declarations (item 64), kept from a greedy search on exact-instruction agreement:
  EXACT (registers and esp offsets compared) 2,694 -> 6,756 of 7,763 instructions. A second search pass on the final form
  found nothing more. Left: the scalar spill homes of the careers flotilla loop and the k/j loops of the late part, the IV base
  field cl picks for CONING/flotilla records (`edi` = &m_year in sh3.exe, &m_subNb in ours; same addresses), operand order of
  `add iv,base` vs `lea r,[base+iv]`.
* **imul 0x174 scan (all sh3.exe TUs, non-MATCH functions):** counts of `imul r,r,0x174` / `0x5d0` / `0x6dd8` equal in ours and
  sh3.exe everywhere; no further hidden unrolled loops.
* **PlayerAwardMedals:** the block 8 loop's own `for (int i` puts the spilled unroll count and the `last*0x174` temp in the
  original slots (9 -> 2). Left: `lea ecx,[ebx+edx]` vs ours `[edx+ebx]` (0x4e8a3c, 0x4e8d3a) in the m_5f00 sums. Dead ends:
  `i[m_patrols[career]]`, `(m_patrols[career] + i)->`, `(i + m_patrols[career])->`, the 1,2,3 sum order (all 2 bytes), an inline
  sum helper by reference/pointer/array (1,220+ bytes: other unrolling).
* Not reached: SaveCareerSection's lea/add order, Serialize's inline budget.
* Scratch of the pass (E:\SH3\build\gi2, removed): pinned variant runner with EXACT / frame-eq / pair-order scores, original
  frame tracker (esp depth over the CFG, callee pops from FileManager.dll's `ret N`), region-size comparer by anchor strings.

## 2026-11-11 eleventh sweep (caller, Sea/TerUtils/TerrainMaps only; gameinfo untouched)
* **Sea CSeaWaves::Update 0x504b30 (STUB) 787 -> 547 bytes, now at the original size (1335 -> 1367), reloc errors 84 -> 35.**
  sh3.exe's first block (spectrum update) keeps two 0x40 down-counters (`mov [esp+0x30],0x40`, `mov [esp+0x2c],0x40`) beside
  z/x as separate memory IVs (z in dt's dead argument slot, fild'ed in place) and strength-reduces the a/b row pointers.
  `for (z = -32; z < 32; z++)` compares against 32 instead; `for (int iz = 0; iz < 64; iz++) { z = iz - 32;` (and the same for x)
  gives the counters and the original size (FITTED loop form, same iterations: no behaviour change). Same result with block-scope
  `int z`/`int x`, `z = -32; for (iz..; iz++, z++)` (553), down-counting forms (553); inner or outer alone 1351 bytes. Left: one
  extra 4-byte slot at our frame bottom (frame_map: every slot one dword above the original's; the first loop's z copy, tv1394).
* Measured, no gain (do not repeat): Update `(float)z` at each use instead of `fz` (both loops: 316 -> 320); SeaFFT 0x505710
  (sh3.exe keeps the new d[n+i].re on the x87 stack and spills im; ours the reverse): function/loop-top `re, im`, chained
  `d.im = im = ..`, no im local (711 bytes), an `r` local (700); TerrainMaps ReadRaw 0x506080 `(float)m_width/m_height` at each use
  (identical code) and separate/reversed `*outX`/`*outY` zero stores (the zero register in ebp stays); TerUtils GetHeight 0x507f70:
  sh3.exe packs fx into x's and lat into z's dead argument slots (frame_map --by-orig); block-scope declarations of every subset:
  identical code. Note: Ghidra's next start after GetHeight is bogus too (the original is cut at 111 bytes in frame_map).

## 2026-11-11 gi3 pass (lea/add order, then the smaller DIFFs)
gameinfo 144 -> **145/156** (CheckDepthReports 0x4fb150 MATCH, 741 bytes). sh3recheck gameinfo + GameInfoSensor: 0 losses;
gameinfo.h unchanged; gameinfo and GameInfoSensor unit tests pass. No logic changes. codegen-recipes item 72.
Method: one function per probe TU (E:\SH3\build\gi3, removed): the TU's globals block plus the function, compiled with the game
flags; every probe reproduced the real TU's bytes for its function (PAM POS 2, SaveCareerSection 6804, ReadCareerFile 35,
CheckDepthReports 2), so variants cost ~1.5 s instead of a 10 s TU compile.
* **CheckDepthReports (MATCH):** the function ends in three tail copies (reload `m_1feacf`, store `m_1feace`, epilogue). sh3.exe
  sends the `!m_1feacf` exit (je at +0x18e) to the first copy and the `m_1feacf == m_1feace` exit to the second; ours had them
  the other way round. Written as a void `?:` statement, `m_1feacf && m_1feacf != m_1feace ? CrewReport(..) : (void)0;`, the
  exits reach the copies in sh3.exe's order (a do/break or goto form of the same tests also gives 0 bytes; nested ifs, `!a || b`
  forms, swapped compares, per-path stores do not). Both report blocks use it (the first block's code is the same either way),
  two lines each, no line moves. FITTED (the original may have used a macro); same predicate and call, so no behaviour change.
* **The `lea r,[a+b]` / `add iv,base` operand orders (PlayerAwardMedals 0x4e8a3c/0x4e8d3a, SaveCareerSection's record loops,
  SetDatesForCareer 0x4ff730's 1 byte): a c2 tie, not a source spelling.** Measured on the PAM probe:
  - unchanged by every spelling (`i[p]`, `*(p + i)`, `*(i + p)` per block and per access; sum orders; literal types `100`,
    `10000`, `0.0f`; `!= 0`, `== true`; `++i`; counters; declaration order of the locals; `unsigned`/`short`/`char` indices,
    a 2-D int array, a nested struct, byte casts, while/do loops in p2/p3 synthetic probes), by 0..63 typedef names before the
    includes, before the function and inside its body (all three flat), by the TMP length (30..100), by dead locals
    (`int d = career + k;` unused, 0..23 of them);
  - flipped by **live** expressions earlier in the function: `g_pz[k] = career + k;` statements at the top flip all three
    `lea` sites together at n = 2, 6, 10, .. (period 4), and at n = 31 only the first; `last + k` flips at n = 3, 7, 11;
    plain `= career` references and memory-to-memory copies do not. So the order is decided by a count of surviving
    expressions (value numbers) before each site, with a per-site phase: sh3.exe's PAM has the block 8 unrolled copy 1 and the
    block 9 remainder loop flipped but not the block 8 remainder, i.e. its IL before the sites differs from ours by an amount
    no code-neutral form found here supplies (identical `if (c) S; else S;` arms leave a compare, unlike item 63's case).
  - SaveCareerSection's flotilla loop (`lea ecx,[edi+iv]` before the base load in sh3.exe, `add iv,edi` after it in ours) does
    not move with these perturbations (the add form stays in all 6 loops; other registers flip with n's parity). Its 16-byte
    deficit is the lea's extra byte per access plus alignment padding: no statement is missing.
  - UpdateRenownInPatrol's second bonus block (fxch/fadd st(1) in sh3.exe, fld st(0)/faddp ours) has the same signature: the
    first and second blocks are the same source and sh3.exe compiles them differently.
* **ReadCareerFile 0x4eb490 (35 bytes): calibrated, not solved.** frame_map on the probe: our `k` is two variables in sh3.exe
  (the flotilla loop's at -0xeec, the later loops' at -0xef4), and the flotilla loop's IV temp (k*0x14) takes the later k's
  slot. Giving the flotilla loop its own `for (int k` reproduces the split variable, but cl still packs it with the later k
  (identical code). Removing one reference of the flotilla k (any sprintf argument, first or last: a count, not the range)
  puts the IV temp into the later k's slot as in sh3.exe (frame agreement 779 -> 793/794 of 814). No natural form with one
  reference fewer was found: per-loop sharing with each later loop, `++k`, while/goto/guarded do/while, `[k++]` in the last
  index: all identical.
* **Init 0x4f0c60 (measured):** 1968 of 2409 aligned frame accesses at the original offset; the misplaced ones are a permutation
  of the 4-byte slot groups -0x15cc..-0x15a0. The largest: `y` (SUBMARINE_AMMO year loop) joins career's slot in ours, while
  sh3.exe has the enclosing loop's `t` there (t and y overlap, so one excludes the other). +4..+24 dummy references of `t` move
  the agreement only 1968 -> 1973, so it is not a plain count tie; open. Listing lines in frame_map output are `#line`-shifted:
  file line = listing line + 833 after gameinfo.cpp:3522 (`#line 2690`).
* **Dead ends of this pass (do not repeat):** EvolvePlayerRank: if/else, `!inCareer` first, statement `?:`, do/break, goto and
  `patrol = inCareer ? .. : 0` forms of the patrol init (all 208: cl threads the two `inCareer` tests into one; sh3.exe keeps
  both and places `patrol = 0` inside the first rank block's layout). ResetPatrolState: struct copy of the slot entries,
  `j` at function scope, while inner loop, `memset(m_reported, ..)` (alone or with the struct copy), `++i`, descending reset
  (byte stores): none gives sh3.exe's shared eax zero for m_reported + IV, nor its single aligned (inner) loop head.

## 2026-11-11 gi4 pass (Serialize inline budget, CheckDamageStatus / LoadCrewHeads faithfulness, small DIFFs)
gameinfo stays **145/156** (no new MATCH). One kept change: Serialize 0x4fb440 10270 -> **10197** byte diffs, 11104 -> 11007
bytes, exact instructions (registers and esp kept) 2082 -> **2657** of 3614. sh3recheck gameinfo + GameInfoSensor: 0 losses;
gameinfo.h unchanged; gameinfo and GameInfoSensor unit tests pass. No logic changes. codegen-recipes item 75.
Method: one-function probe TUs (the TU's lines 1-126 plus the function and its TU-local helpers) with a variant runner that
never writes the real source (E:\SH3\build\gi4, removed); every probe reproduced the TU's bytes for its function.
* **Serialize, call list against sh3.exe (0x4fb440, capstone):** sh3.exe inlines SerializeInt/SerializeByte/SerializeString,
  WriteByte/ReadByte and ReadString everywhere (no calls to them), calls WriteString 0x409660 once and ReadBytes 0x4b36b0 once
  (from the inlined ReadString), ReadInt 0x409430 from g_startYear on (3 sites before the string) and WriteInt 0x429230 from
  m_tubeCounts[0] on: `RRR S B RRRRR (WR)x20`. Ours was `RRR S B R x12 (WR)x13` (WriteInt inlined 7 sites too long). The
  ReadInt cut already matched.
* **Kept: `__forceinline bool SerializeByte(void*)` returning the WriteByte/ReadByte result** (the form of
  SH3/Pages/NetStream.h's CNetStream::SerializeByte, which other TUs' MATCHes fixed). WriteInt cut 4 sites earlier
  (`RRR S B R x9 (WR)x16`), the earlier code aligns much better (exact +575). Plain `inline bool` refuses two byte sites;
  `__forceinline void` and the bool/forceinline SerializeInt/SerializeString forms alone change nothing.
* **The budget is quantised in callee locals (measured):** any one extra local in WriteInt (`unsigned int n = pos + 4;`, a
  `buffer` copy, `k = 4`, `bool t`, `bool r`, `bool e`) moves the WriteInt cut 2 sites earlier with the ReadInt cut kept
  (`R x7`, exact 2681, not kept: no evidence for the local); any two move the ReadInt cut one site early. Statement forms
  that compile to the same callee (`pos = pos + 4`, ReadString with a `len`/`ok` local, `&&` form, a `char *e`) change
  nothing. A bool SerializeInt (`return writing ? WriteInt(..) : ReadInt(v);`) plus one WriteInt local gives exactly the
  original size (10592) and the original gap of 8 sites between the two cuts, but both cuts 2 sites early (exact 1958).
  Fewer call sites (g_gaugeRecord as one loop of 11, the 44-byte flag block as a loop of 44, g_gaugeRecord2 as a loop of 44)
  move both cuts much later: inlining is decided per IL site before unrolling.
* **Loop shapes that differ from sh3.exe (code facts):** sh3.exe keeps `for (i = 8; i < 11; i++)` over g_gaugeRecord rolled
  (`mov ecx,0x5fd852 .. cmp ecx,0x5fd85e / jl`), ours unrolls it; `i != 11` keeps it rolled but tests `jne` (not the
  original); `<= 10`, own counter, while: unrolled. sh3.exe's g_gaugeRecord2 loop compares a pointer IV against
  `0x5fd912`, ours an offset against 0xb2. `ebx = 4` for `pos += 4` from the m_1d9e90 loop on (ours an immediate).
* **CheckDamageStatus 0x4f91d0 (1056): logic faithful** (REA decompile against the source: the four parent-chain searches
  and their 0x40/0x41/0x42/0x7a/0x7b item selects, UpdateGauge2/UpdateGauge/UpdateHull argument orders, the 44-entry count
  at +0x1da38c/+0x1da452, both WatchReports (cat 0, msgs 6 and 2, line 4639 `new`, the pFlag store), the m_1fea90 reset and
  the returns all agree). Codegen: sh3.exe keeps the 44 loop rolled (9 instructions, pointer IV on m_onBoard, index for the
  flags, the count in edx); ours unrolls it 4x. No source form found: own/short/char/unsigned counter, `44 > i`, a bound
  local, nested ifs, `continue`, while, do/while (same unroll; do/while and `44 > i` change the earlier layout to sh3.exe's
  block order but leave 962 bytes), pointer IVs, an add of the condition; 0..63 typedef sweep in front of the function: flat.
  Our frame is 4 bytes larger (0x12c vs 0x128).
* **LoadCrewHeads 0x4e3a30 (965): logic faithful** (REA): getcwd, the OFF/POS chdir, eight memsets and the 20 counters,
  the nation/kind loops (`.`/`..`/attrib tests, Helmet/HPhones by-value FindHeadModels calls with sh3.exe's push order),
  `.tga`/`_B.tga`/`.dat` names, the h2 == -1 early exit (`_findclose(-1)`), the two ScanHeadFolder and Casket blocks with the
  cwd restores. Codegen: sh3.exe caches chdir in ebx from the entry (both first chdir arms share `call ebx`) and keeps
  `officer` in its argument slot (re-read per test); ours keeps officer in bl and chdir in esi. `chdir(officer ? A : B)` and a
  pointer local give 961 bytes (exact 303 -> 368, the `mov eax / push eax` form, not sh3.exe's pushes); `!officer` first and a
  pre-initialised `res`: no change.
* **EvolvePlayerRank 0x4e3290 (186 positional, 2 instructions):** the whole body is sh3.exe's except where `patrol = 0` goes:
  ours `xor esi,esi` before the second `inCareer` test, sh3.exe in an out-of-line block after the first rank block
  (`xor esi,esi / jmp`). Every else-arm form (if/else, `!inCareer` first, statement `?:`, goto, careerif, nested, `career =
  m_curCareer; if (!inCareer) career = 0;`, patrol before career) threads the two tests (246 bytes); do/break and `?: (void)0`
  keep the pre-store (252); `switch (inCareer)` keeps both tests but tests with `dec al` and places the else-arm first (256).
  0..63 typedef sweep: flat.
* **ResetPatrolState 0x4e10e0 (99):** two differences: cl hoists the `xor eax,eax` of the 8-float memset above the g_lastHull
  store, and m_reported's dword+word zero uses a fresh `xor ecx,ecx` (sh3.exe: the surviving eax); our outer copy loop head
  is aligned with a `jmp` over the padding (sh3.exe: only the inner head padded, no jmp; 16 bytes). Measured, no fit:
  do/while and goto outer loops, a flat 48 loop (395 bytes, other code), zero loops for the gauges (`= 0`, `= 0.0f`), memset
  of m_reported, an own counter; a redundant `if (i >= 4) break;` in the outer body removes all loop padding (401 bytes) and
  adds a dead guard; m_reported zeroed after the copy loop gives 45 bytes (order differs from sh3.exe: not kept).
* Not reached this pass: UpdateRenownInPatrol (gi3: same-source tie), ReadCareerFile's one-reference-fewer form, Init's
  t/y slot, SaveCareerSection.

## 2026-11-11 twelfth sweep (helper hB12)
scene 43/47 unchanged (no new MATCH); DrawMuseum 0x4d90f0 1966 -> 1950 byte diffs (size 2748 -> 2792 of 2833, exact
identical instructions 501 -> 539 of ~696), CSceneLoader::Answer 0x4da190 1249 -> 1344 positional byte diffs (the
function grew toward the original: 2476 -> 2492 of 2536; exact 586 -> 604). sh3recheck scene before and after each kept
change: 0 lost; vftable_check on a fresh scene object: 0 mismatched slots; game unit tests (Sea, TerUtils, font, gameinfo,
GameInfoSensor) pass. No header changed (scene_decls.h is shared with SH3/Game.cpp: the helpers are TU-local); TU line
count, annotation lines and __LINE__ uses unchanged. Sea.cpp untouched (measured only).
* **Logic fix, DrawMuseum: `sCamera::EnableDepthTest(true)` once, before the pass loop.** sh3.exe calls it at 0x4d9275
  (`push 1 / call [EnableDepthTest]`) and the second pass jumps back to 0x4d9280, after the call (`jmp` at 0x4d98e3); ours
  called it at the top of every pass.
* **DrawMuseum, kept (FITTED forms, same behaviour):** `cam` declared after the early return (sh3.exe forms &m_camera with
  its own `lea ecx` in the "Camera out of sectors" path and pushes edi late); the fog pair copied with `memcpy(fog, p, 8)`
  in both branches and the colour assigned after the scale statements (sh3.exe: integer moves into fog[0]/fog[1], reloads,
  the colour load `mov ebp,[eax+8]` in the shared tail: the block is now instruction for instruction); the quad positions
  through an inline `SetQuadPos(p, x, y, z)` (sh3.exe evaluates z, y, x and stores x, y, z, 0x4d9529); the fade colours as
  four component statements followed by `q3 = q0; q2 = q0; q1 = q0` struct copies (sh3.exe reloads q0.x as an integer and
  stores q3, q2, q1 in that order); the gradient alpha through an inline `LerpF(a0, a1, t)` (sh3.exe loads a0 once per
  expression, `fld [0x7d0] / fld [0x7e0] / fsub st(1)`, while the rgb terms load c0 twice).
* **DrawMuseum, measured (not kept):** the prologue keeps a self-copy `mov eax,[esi+0x370] / mov [esi+0x370],eax` and
  stores `m_930 = 1.0f` before both multiplies; `m_14 *= 1.0f`, `m_14 * 1.0f`, a float* walk, an inline `MulF(d, s)`, a
  scale local, `m_930 * x` operand order: no self-copy, no change. The underwater top/bottom sums: sh3.exe computes
  `h*10` and `h*-10` first and does not CSE `m[2]*10` / `m[0]*0` between the two (ours does); `(h * 10.0f) * m[1]` operand
  order alone: identical code. A function-level `a0` local hoists the load out of both expressions (worse).
* **Answer, kept:** the material case's texture directory as `(high ? chdir(a) : chdir(b))` (sh3.exe pushes per arm and
  shares one call, 0x4da80e); the header case through `Chunk()` at each use (sh3.exe RMWs `add byte [eax+8],-2` and
  reloads the chunk pointer after the flag stores, 0x4da5b8) with `char *h = Chunk(); g_bObjectUnlit = !(h[8] & 8);
  h[8] |= 8;` for the no-lighting block (best exact; `bool unlit` first then the RMW gives sh3.exe's two loads but the
  stores in the other order, 593).
* **Answer, measured (not kept):** sh3.exe inlines the CSceneSector ctor (`call [sSectorAlignedBox ctor]` + vptr store,
  0x4da4af-0x4da4b5); ours calls an out-of-line `??0CSceneSector` (/Ob1 rejects the in-class ctor in this large function).
  A TU-local `__forceinline` copy of the class (measurement) gives the original sequence exactly (1141 positional diffs);
  the natural lever is open (scene.h is shared). The material case's "already loaded" block is the fallthrough in sh3.exe
  (`je 0x4da8a2` to the format warnings); `if (*ml && memcmp(..)) {} else {..}` and an early-return copy (tail-merged
  expectation) do not move it. Sea CSeaWaves::Update 0x504b30 (547): iz/ix indices for the tables (553), `(float)z` at
  each use instead of fz (546, exact +4), fz from `iz - 32` (identical): not kept.

## 2026-11-11 thirteenth sweep (caller, game\* except gameinfo)
SunHalo 10/12, font 18/20 (no new MATCH). sh3recheck on the touched TUs before and after: 0 losses; font/Sea unit tests pass.
No header changed; line counts and CRLF unchanged.
* **Logic fixes, font CFontBase::Render 0x50e530 (NaN behaviour of two float compares, item 51 reading rule):** the line
  loop's stop test is `!(cy - .. >= y - h)` (sh3.exe 0x50e783 `test ah,1 / jne`: it also stops on NaN; ours was `<`), and
  the glyph clip test is `!(.. + cx <= x + w)` (0x50e971 `test ah,41h / jp`: it also clips on NaN; ours was `>`). Exact
  instructions 431 -> 434 of 496, positional 770 -> 767.
* SunHalo Update 0x503ce0: `float cur = m_intensity; m_intensity = cur + (..alpha - cur) * 0.2f;` (sh3.exe 0x503de3 loads
  m_intensity first and uses it twice from st(1), then `fstp st(0)`): exact 134 -> 138 of 237.
Measured, not kept (do not repeat):
* Gauss 0x504800 (3): `g` result local, operand order, double casts, l reused, `-2.0f * l`, `fastcos` call at the return or
  through an argument local: same 3 bytes or worse.
* SetupShaders 0x5022c0 (6): err re-read in both arms, a `vp` copy, `if (err)` order, assignment-in-test, a `float* p` for
  LoadVParameters; c[12][3] store moved first (31), through a row pointer, `*&`, a float copy: all 6 or worse.
* CTerrainMaps ctor 0x506b60 (7): `char *b` local before/after the memset, `memset(m_buffer = new ..)`, `(char*)memset(..)`,
  EngAlloc direct, m_view/m_buf member and operand orders of the size: 7-226.
* CMineItem::Place 0x50b740 (70): sh3.exe's frame has an unreferenced 8-byte slot below x (x 0x58, z 0x60, y 0x68) and
  packs ddz with rx (y alone at the top); minDepth is stored/popped. statement orders and casts of the minDepth/depthRange
  lines (70-99), every local hoisted to function scope (identical: cl splits webs). A FITTED `double p[3]` for x/z (p[0..2]
  in several assignments) gives 59-64 bytes, exact 128 -> 135..141, but no assignment reproduces both the hole and
  minDepth's slot: not kept.
* TerUtils GetHeight 0x507f70 (72): sh3.exe packs fx into x's and lat into z's dead argument slots (the leas are taken
  before x/z are pushed). Block scopes for lon/lat/sx/sz: identical; an inline square helper: 192.
* UpsampleHeights 0x507670 (837): sh3.exe unrolls the 4x4 ctrl copy with four row-pointer IVs ([eax-8], ecx, [esp+1c],
  [esp+14]); ours keeps the c loop rolled and rebases r0..r3 on ctrl. The copy written out (16 stores) gives the unrolled
  shape (structural 109 -> 123 of 287, size 1044 vs 1035) but the rest (EngAlloc cached in ours, dim/stride/out registers,
  `n + 4` kept as a value in sh3.exe) is far off; not kept. Index forms, a nested r loop, a row-pointer array: worse.
* ReadRaw 0x506080 (409): ours caches 0 in ebp from the prologue (sh3.exe: immediates, `push ebp` only before the row
  loop). Calibration: `int ay = 1` alone removes the cached zero (size 487 -> 503 of 516) while removing any other 0
  reference does not; ay positions/forms, fopen-block forms, separate outX/outY stores: identical. A `char* dst = buf`
  copy (sh3.exe keeps the advancing buffer in outY's dead slot) gives exact +10 but was not kept alone.
* CLocations::Load 0x50d420 (172): this ebp / EngAlloc ebx (sh3.exe the reverse); lat/long statement forms and +1/+2
  dummy `this` references in the loop: identical code (not a count tie).
* UpdateNormals 0x508920 (85): dx0/dx1 slot swap and the c/r load order: declaration order, `-(dx1 - dx0)`, split
  statements: 85 or worse.
* scene Message 0x4d9eb0 (11, case 11 late fstp): union, float local, memcpy, other dead argument slots: identical.
* ComputeHorizon 0x502930 (891): sh3.exe sets i, i-64, i+64 before the cx ftol; `qx = i + 64 - cx` forms and the z
  equivalents compile identically (cl reassociates).
* SunHalo Update: w/h as the clamped x1/y1 reused (`w -= x0`) puts x0 and h in sh3.exe's slots but w not in cam's dead slot
  (exact 123): not kept.

## 2026-11-11 gi5 pass (codegen-recipes items 80-83 applied in the real TU)
gameinfo **145 -> 146/156** (SetDatesForCareer 0x4ff730 MATCH). sh3recheck gameinfo + GameInfoSensor: 0 losses after every
kept step; gameinfo.h unchanged; gameinfo and GameInfoSensor unit tests pass. Line count, every annotation line and every
`__LINE__` / `#line` line unchanged (checked by script against the pre-pass copy). No logic changes. Method: a pinned variant
runner on the real TU (E:\SH3\build\gi5, removed), objects compared with re/experiments/unroll/cmpf.py.
* **CheckDamageStatus 0x4f91d0: 1056 -> 953** (1567 -> 1515 bytes of 1506; difflib-matching instructions 340 -> 349 of 467).
  WatchReport gets CrewReport's `bool stopCompr` tail (`if (stopCompr) GetTimeComprManager()->SetTimeCompr(1, 1.0f);`), both
  sites pass `false`: the folded test switches the unroller off (item 80) and the 44-entry count loop is sh3.exe's
  instruction for instruction (pointer IV `lea ecx,[ebp+0x1da38c]`, `mov bl,[eax+ebp+0x1da452]`, count in edx; only the
  loop-head padding differs). Binary evidence for the parameter: WatchReport is inlined, so there are no pushes to read; sh3.exe
  takes the date once (one 0x4d66f4 call) and has no 0x50eccc/SetTimeCompr call in the function, which is consistent with
  `false` but cannot show the parameter. Both report sites `new` at line 4639, i.e. the original inlined the same line-4639
  helper family as CrewReport (which has stopCompr), so the parameter is the most plausible real form; still FITTED.
* **Serialize 0x4fb440: 10197 -> 9964** (11007 -> 10751 bytes of 10592). A FITTED `FoldPin(false)` (forceinline, `if (b)
  g_lastHull = 0.0f;`) keeps `for (i = 8; i < 11; i++)` over g_gaugeRecord rolled as in sh3.exe (0x4fcab6..0x4fcb46): now 20
  loops like the original. No real source form found (NetStream.h's helpers have no narrow constant argument; `if (b) return;`
  is not a trigger). The inline cut (item 81) is unchanged by the pin (`RRR S B R x9 (WR)x16`, sh3.exe `RRR S B RRRRR
  (WR)x20`). Measured with the pin, not kept (all callee-size fits): bool SerializeInt `RRRRR S B RRRR (WR)x21` (9247, both
  cuts early: R by 2, W by 1); one dead local in WriteInt or in ReadInt: W +2 (`(WR)x18`, R kept); one in each: R -1, W +2;
  two in one callee = one in each; two in WriteInt + one in ReadInt: R -2, W +3; bool SerializeInt + a WriteInt local: W 22;
  a live `n = pos + 4` local in WriteInt with the pin makes WriteInt and ReadInt calls at every site; dead caller code
  `if (0) { s->WriteInt(..); }` changes nothing. No combination gave R 28 / W 20.
* **SetDatesForCareer 0x4ff730: MATCH** with one zero-trip pin on the opening-brace line (`{   for (int z0 = 0; z0 < 0;
  z0++) ;`, FITTED, item 82); 3 pins or the pin after the declarations also match, 2 or 4 do not. No TVector push_back site
  in the function (item 12 does not apply); every other function unchanged.
* **Init 0x4f0c60: 13382 -> 4012** (size still the original 32392; difflib-matching instructions 5355 -> 5660 of 7763). Two
  changes: (1) one zero-trip pin at the top (FITTED, item 82) fixes the 0x4f4e12..0x4f4f2e block, which was 16 bytes short;
  per-call offsets showed the exact size had cancelled that against (2) 16 extra bytes in the EQUIP loop's Name test: sh3.exe
  0x4f8551 branches `test e / jne; cmp i,2 / je; jmp; cmp e,2 / je; cmp e,4 / jne`, i.e. `if ((e == 0 && i == 2) || e == 2 ||
  e == 4)`; our `e == 0 ? i == 2 : (e == 2 || e == 4)` built a `sete` value and threaded the else arm (same predicate: the
  form is a source fact, not a fit). Without the pin the || form gives 14129 at 32376 bytes. Left: IV bases and register ties
  (calls 397-431 around 0x4f6838 up to +10 bytes, 107-115 +4).
* **Measured, no gain (do not repeat):** PlayerAwardMedals top pins 1..8 in the real TU = the probe (3 or 7 pins: 1 byte,
  0x4e8b4b left; not kept). UpdateRenownInPatrol: top pins 1..6 (202 or 1126), 1..4 pins before the m_32 block with `;`,
  `renown += (float)z;`, `renown = realism * renown;` bodies (202..258), item 83 forms in the second block (`(float)(..)`
  bonus 208, `renown = (renown + bonus)` 224, `+= (float)bonus` 202). EvolvePlayerRank, ResetPatrolState, LoadCrewHeads:
  top pins 1..4 identical. ReadCareerFile: 1/3 pins identical, 2/4 pins 6577/6708. SaveCareerSection: 1/2 pins 6830, 3/4 6788.

## 2026-11-11 fourteenth sweep (caller + helper hB14)
scene 43/47, TerUtils, TerrainMaps, Locations unchanged (sh3recheck scene 0 losses; TerUtils/Locations restored, hash-checked).
* **Logic fix, scene CSceneLoader::Answer case 6 (hB14):** the animation-key log test is `duration >= 0.5f` (sh3.exe 0x4daa71
  `fcomp [0.5] / test ah,1 / jne`: no log on NaN; ours `!(duration < 0.5f)` logged on NaN). Answer also has the object case's
  failure path as `goto obj_done` to the shared tail (FITTED; sh3.exe 0x4da71a jumps back to 0x4da6db): exact 621 -> 630,
  2492 -> 2476 bytes (sh3.exe 2536, the gap is mostly the inlined CSceneSector ctor).
* **CSceneSector ctor (measured):** item 81's per-site limit (`/d2inlS24` inlines, `/d2inlT1000` does not); a probe inlines it
  in switches of up to 3 cases only, sh3.exe in case 0 of an 11-entry switch: the original ctor was cheaper or `__forceinline`
  (scene.h, shared, unchanged).
* DrawMuseum re-read: no logic difference; frame slots F+0xc/0x18/0x1c of sh3.exe are unreferenced (the 0x10 frame gap).
* Measured, not kept (caller): UpsampleHeights 0x507670 copy variants (per-column `float* p`: unrolled 16 copies, 1055 bytes,
  986 diffs and LoadTile loses its MATCH; nested c/r 867; row IVs in the x loop stay rolled; one statement per iteration
  unrolls, two do not: the unroller's size limit, not item 80); CMineItem::Place `double y` 70 -> 68 (slot at -0x14 still not
  reproduced). ReadRaw: sh3.exe homes j in outX's and ay in right's dead argument slots (0x506182/0x50619b), no new form tried.
Dead ends (hB14): DrawMuseum top/bottom spellings, a `float&` top, `a[3]`/`b[3]` point arrays (603 exact), `float fog[3]`;
Answer `if (sub == ..)` for the sub switch (1952), the material "already loaded" block first (2504, not merged).

## 2026-11-11 gi6 pass (per-call offsets, reference locals, two layout fixes)
gameinfo stays **146/156** (no new MATCH). sh3recheck gameinfo + GameInfoSensor: 0 losses after every kept step; full sh3recheck
(141 TUs) after each header change: 0 losses; gameinfo and GameInfoSensor unit tests pass. Line count, every annotation line
and every `__LINE__` / `#line` / `new(__FILE__, N)` line unchanged (linecheck script against the pre-pass copy). Method: a
pinned variant runner on the real TU (hash-checked restore) plus a one-function probe of Init (lines 1-127 + Init, 2.7 s per
variant, byte-identical to the TU), objects compared per call (ours minus sh3.exe offset at each call, in order).
* **Init 0x4f0c60: 4012 -> 418** byte diffs at the original size (32392; every call at sh3.exe's offset, call deltas all 0).
  - **Reference/pointer locals the original did not have** (codegen-recipes item 89): `SSubmarineCfg &sub`, the FITTED
    `SCompartmentCfg *comps = &m_comps[0][0] + s * 15` and `SCompartmentCfg &c` in the SUBMARINE loop become
    `g_submarineCfg[s].` / `m_comps[s][k].` at each use: 4012 -> 1180 (sh3.exe's IV bases: 0x5fd334 = &cfg.m_nrMaxOff,
    &m_comps[s][k].m_count kept in [esp+0x34]; the flotilla-loop reload at 0x4f1a36 (+4) went away with them, a global
    register effect). `SFlotillaCfg &f` and `SConingType &ct` likewise (`m_flotillas[k].`, `m_coningTypes[i].`), and the gi5
    top zero-trip pin is **removed** (with the references gone it costs 16 bytes): 1180 -> 491. No FITTED pin left in Init.
  - **Logic fix (layout), Flotilla.cfg:** sh3.exe stores NbStartingDate%d at +0xc and NbDate%d at +8 (0x4f5266 `mov [ecx],eax`,
    0x4f528f `mov [ecx-4],eax`, IV = &m_flotillas[k] + 0xc) and the Date/Month/Starting loop counts +8 (0x4f5501). gameinfo.h
    SFlotillaCfg now names +8 m_nbDate and +0xc m_nbStartingDate; the loop runs to m_nbDate. (SH3/GameShared.h's view of the
    same record still names them the other way round: CareerUtils/PageCareerMain/PageUboat read +8 as "m_nbStartingDate". Not
    changed here; for the owner of GameShared.h.)
  - `int y = m_date[m] - 1939;` before the `if (m_starting[m])` test (sh3.exe 0x4f55de computes it before the `je`): 461 -> 419.
  - **Logic fix (layout), SSubmarineCfg (gameinfo_decls.h):** sh3.exe writes Name%d at +0x34 + i*0x14 (0x4f66e2 `add eax,0x30`
    on the +4 IV), so `m_version` is [6] (0x1c..0x33) and `m_name[6][0x14]` starts at 0x34 and ends at m_year (0xac); our
    `m_version[5]`, `m_name` at 0x30 and a pad `m_0a8` wrote the names 4 bytes low. 419 -> 418. Size unchanged (0xe0).
  - Left (418): scalar spill-slot packing only (frame_map: 2019/2436 accesses at the original slot; career's lowest slot holds
    the j/m/t/s/sp/i counters in sh3.exe, the Flotilla IV temp and the SUBMARINE_AMMO `y` in ours), plus the m_starting byte
    store's register order. A greedy search over all 95 `for (int X` / `for (X` scopings in the probe: no single flip helps
    (local optimum). Zero-trip pins before the flotilla loop (1..4) and flotilla-index spellings (`(&..)->`, `+ i`, int view,
    `(n + base)->`, unsigned, own block, nf limit) did not touch the careers-loop flotilla association before the reference fix (which removed it).
* **CheckDamageStatus 0x4f91d0: 953 -> 572** (1515 of 1506 bytes). sh3.exe reloads `z->m_zone->m_children[i]` and the
  `g_itemEquipIdx[..m_type->m_id]` lookup for the UpdateGauge2 call (0x4f9489): the source reads `z->m_zone->m_children[i]` at every
  use, no `SDamageZone *c` local (the `c = ..` re-assignment form was CSE'd; nested ifs or a second local `c2` are too). Calls
  4..14 now at sh3.exe's offsets. Left: the loop head's node reload (-4, `mov ecx,[esp+0x28]` in sh3.exe), the report tail
  (+18: ours keeps `this` in esi across the first QueueMessage and spills &m_1fea90; sh3.exe reloads this and recomputes
  `lea eax,[ecx+0x1fea90]` after AddEntry), counter slots (nDamaged/nWorse swapped, hullIntact on top in sh3.exe).
  Measured, no change: `rec` replaced by `n->m_rec` (worse, 1252), n declared outside / while loop, `const T &value` in WatchReport.
* **SaveCareerSection 0x4e4940 (per-call):** 92 calls each; deltas -1 per flotilla store pair (`lea ecx,[edi+iv]` is one byte
  longer than our `add`), then -7 at the E0 loop: sh3.exe pads that loop head (0x4e5149, 7 bytes), ours would need 12 and is
  not padded. So the whole 16-byte gap is the lea/add register choice plus the padding it moves; no statement missing.
* **LoadCrewHeads 0x4e3a30 (measured):** `res = chdir(officer ? A : B)` gives sh3.exe's registers (chdir in ebx from the entry,
  officer re-read from its slot) but `mov eax,A / push eax` instead of sh3.exe's tail-merged per-arm pushes (977 at 1392
  bytes; not kept). sh3.exe also computes the helmet FindHeadFiles arguments (esi/edi) before the arm's chdir call (0x4e3c01),
  i.e. the loads precede the chdir in the original's IL; no natural source form found.
* **Measured, no lever:** ReadCareerFile (slot pair 0x10/0x18 only, all sprintf arguments read the same counter), ResetPatrolState
  and EvolvePlayerRank as gi4/gi5, Serialize (first ReadInt call 95 bytes early in ours: the inlined head's registers, ebx=4
  in sh3.exe), UpdateRenownInPatrol (call offsets equal; the fxch tie).

## 2026-11-11 gi7 pass (Init's spill slots, LoadCrewHeads' helper)
gameinfo **146 -> 149/156** (Init 0x4f0c60 MATCH, 32,392 bytes; LoadCrewHeads 0x4e3a30 MATCH, 1,408 bytes; PlayerAwardMedals
0x4e86a0 MATCH, 2,022 bytes; SetDatesForCareer 0x4ff730 keeps MATCH without its gi5 FITTED pin). sh3recheck
gameinfo + GameInfoSensor after each kept change: 0 losses; no header changed; gameinfo and GameInfoSensor unit tests pass.
Line count, every annotation line and every `__LINE__` / `#line` / `new(__FILE__, N)` line at its position (apply script
against the pre-pass copy; the four careers/patrols `new(__FILE__, __LINE__)` lines keep their text apart from `for (int i`).
Method: variants only on copies of the TU (E:\SH3\build\gi7, removed), Init as a one-function slice (lines 1-127 + `#line
2690` .. Init, byte-identical to the TU), scored by positional diffs, per-call offsets and frame_map agreement; the kept
forms written by an apply script that refuses unless the source equals the pinned copy. No logic changes (the new MATCHes
are byte-identical to sh3.exe). codegen-recipes item 91.
* **PlayerAwardMedals (2 -> 0) and SetDatesForCareer (pin removed):** the same IL-local count. PAM's two `lea [a+b]` sites
  (0x4e8a3c, 0x4e8d3a) need three or four of its six `for (i = ..)` loops on their own `for (int i` (one or two flip one
  site; kept: the first reset loop, the block 7 and 9 loops and the medal copy, lines 3059/3068/3090/3110; 3059+3068+3110
  and 3059+3090+3110 also match). SetDatesForCareer: the first loop `for (int i = idx + 1` (or the second) gives the tie at
  0x50003a that the gi5 zero-trip pin gave; without either it is 1 byte off; `for (int i` with the `int i;` removed (one i,
  VC6 style) is the pin-less count again (1 byte). The pin is gone.
* **Init (418 -> 0).** frame_map by original slot: sh3.exe's lowest scalar slot (career's, [esp+0x10]) also holds the
  counters of 18 loops: Flotilla j (3943) and m (3963), the COLOR/RenownStep loops 4088/4097, s (4124), t (4177),
  4279, 4289, the seven gun loops 4332..4386, 4402, e (4420), sp (4462). Ours had them in five other slots and the
  Flotilla IV temp (&m_flotillas[k], 18 references) and the SUBMARINE_AMMO `y` (20) in career's. A frame slot belongs to
  a symbol, and the packer takes symbols by reference count: one function-scope `cnt` used by all 18 loops (all
  sequential, none nested in another) sums their references, comes right after career and fills its slot. Alone this
  gives frame agreement 2019 -> 2410/2436 but flips two `lea`/`[a+b]` operand-order ties (the aircraft
  m_classNameAircraft site 0x4f4ca0 and the careers-block stores `[edi+ecx+K]`), and they move with the number of IL
  locals, not with the frame: merging removes 17 for-scoped locals. The original's count comes back with the
  careers/patrols `for (i = 0; i < 111` / `for (j = m_nPatrols` loops (3604-3613, 3799-3808), the kills loop (3894) and
  the crew-slot loop (4170) counting with their own `for (int i` / `for (int j` (code-neutral alone: their counters are
  in registers): 0 bytes, frame 2436/2436. The name is free (`cnt`, `q` the same); the function-scope `i` instead of a new
  symbol is not (other uses: 14k bytes).
  - Measured on the way (do not repeat): merges of 3..17 of the loops all flip the aircraft tie except a few 2/3-loop
    subsets; declaration position of the merged variable, 14-49 typedefs or unused `int` declarations: no effect;
    zero-trip `for (int z..)` loops at the function's end: 13..19 compensate the merge (1..11 and 31 do not), so the tie
    reads a count of IL locals in a window, not a mod-64 ordinal; pins before the site: no effect.
* **LoadCrewHeads (965 -> 0).** sh3.exe computes `set->m_helmetDat[n]` / `m_helmetTga[n]` into esi/edi before the arm's
  first chdir (0x4e3c01) and ends each arm with its own `lea / push` of nation.name, only the `call ebx` shared
  (0x4e3c22, 0x4e3c5b). Both are the arms being calls of an inline helper whose arguments are evaluated first:
  `HelmetFiles(in, path, out, dat, tga, nation)` = `chdir(in); FindHeadFiles(path, dat, tga); chdir(out);
  chdir(nation);` (FITTED name/order; on the free line before the function). With it item 87 resolves by itself: chdir
  gets ebx from the entry (the merged first `call ebx`), officer stays in its argument slot. Calibration first (item 88
  method): one `g_rpP = (void*)&chdir;` in the kind loop's `.dat` block already gave sh3.exe's head, i.e. chdir needed
  about one dense reference more; the helper's own late chdir supplies it. Local pointers instead of the helper: 12 bytes
  (the d2 tails merge); the helper without the per-arm chdir(nation.name): 35 calls (one tail merged too many).
* **CheckDamageStatus (572, unchanged).** The loop-head reload (`mov ecx,[esp+0x28]` after a 2-byte pad in sh3.exe, ours
  `mov ecx,eax` before the head) is n treated as memory-resident on both edges (entry and latch both leave it in eax);
  while/do-while/`!= 0`/function-scope n/rec forms and a `ctl` local: identical. Report tail: a member-pointer
  WatchReport (`T CGameInfo::*`, address taken after AddEntry) compiles to the same IL (the address is CSE'd with the
  `nWorse > m_1fea90` compare either way); dummy references of date/nWorse/sim/this before the second report and the
  else-arm store moved: 557-559, no tail form. The counter slots follow the tail (hullIntact shares tv733's slot, the
  spilled &m_1fea90).
* **ReadCareerFile (35, unchanged).** frame_map with the flotilla loop on its own `f`: slot A holds f + the later k (32
  references) in ours, the flotilla IV temp tv2636 + k in sh3.exe: f and the IV temp tie at 8 references. Own counters
  for the middle/late loops change code (-16 bytes, an IV); zero-trip loops at the end or the top (diagnostic): no flip.
* **SaveCareerSection (6788, unchanged).** The flotilla-loop lea/add choice does not move with own-scoped or merged
  counters (14 loops) or with 1..16 zero-trip loops at the end/top: not the IL-local count of Init's ties.

## 2026-11-11 gi8 pass (item 91's counter scoping and IL-local counts on the seven open functions)
gameinfo **149 -> 151/156** (SaveCareerSection 0x4e4940 MATCH, 10,054 bytes; ReadCareerFile 0x4eb490 MATCH, 9,699 bytes).
sh3recheck gameinfo + GameInfoSensor before and after each kept change: 0 losses; no header changed; gameinfo and
GameInfoSensor unit tests pass. Line count, every annotation line and every `__LINE__` / `#line` / `new(__FILE__, N)` item at
its position (apply script against the pre-pass copy; the two `#define`s went on blank lines 2748 and 3250). No logic changes
(both new MATCHes are byte-identical to sh3.exe). codegen-recipes item 92. Method: one-function slices (lines 1-127, every
`#line`, the function; byte-identical to the TU for each function used) and full-TU copies (E:\SH3\build\gi8, removed),
scored by positional diffs (relocs masked, as sh3match) and exact instructions; the apply script refuses unless the source
equals the pinned copy.
* **SaveCareerSection (6788 -> 0).** The flotilla loop's `lea ecx,[edi+iv]` (sh3.exe) vs our `add iv,edi` and every later
  operand order follow the number of IL locals that survive to loop optimisation: N zero-trip `for (int z..) ;` loops before
  `ini->SaveFile(false)` give 6788 for N = 0..13, 6844 for 14..22 and **0 for every N in 23..80** (at the opening brace only
  N = 24, 28, 32, .. match: period 4). Only loops with their own counter count: N loops on one shared counter, a single loop
  declaring N counters, dead or `if (0)` locals, unused arrays, value copies (`int v = rec.x; Set(.., v, 0)`), inline calls
  with parameters or locals: all 6788. Merging the 14 counters into one moves the threshold to 27 (not +13), own-scoped
  counters leave it at 23. Kept: `GI_SCS_PINS` (24 zero-trip loops, a FITTED `#define` on the blank line above the function)
  before SaveFile. gi7's "1..16 zero-trip loops" stopped short of the threshold.
* **ReadCareerFile (35 -> 0).** By original slot: sh3.exe keeps the flotilla k alone in [esp+18h] and the flotilla IV temp
  plus the counters of the medal loop and the seven tube loops in [esp+10h]. Those eight loops counting with their own
  `for (int k` (the flotilla, E0, key-table and equipment loops keep the shared `int k`) give exactly that slot map, but the
  eight extra locals flip the flotilla store to the add form and the `[a+b]` operand orders (6705 bytes). Subset search
  (all subsets of up to 3 of the 14 loops; all 256 subsets of loops 5..12 with/without own flotilla counter; x 0..6 own
  register loops; local search over {shared k, own, k2, k3} per loop): best without pins 8 bytes (medal + ForeTube left).
  The count lever settles it: with the eight own loops, 77..129 zero-trip loops before the closing brace match (130+:
  C1061, nesting limit); at the top only 49, 53, .. (period 4). Kept: the eight `for (int k` (real form, item 91) plus
  `GI_RCF_PINS` (96 zero-trip loops, FITTED `#define` on blank line 3250) before the closing brace.
* **Measured, no lever (do not repeat):** zero-trip loops 1..121 at the top and the end of ResetPatrolState (99),
  EvolvePlayerRank (186) and CheckDamageStatus (572): identical code at every count; own-scoped counters for ResetPatrolState's
  loops / function-scope j, CheckDamageStatus' zone and 44 loops (own, both, `int i` removed): identical. UpdateRenownInPatrol:
  pins 1..123 (top and end) never fix the fxch block (202 / 240 / 1108 / 1126 bytes), one function-scope `bonus` for any
  subset of the three bonus blocks: identical. Serialize (call list sh3.exe `RRR S B RRRRR (WR)x20`, ours `RRR S B R x9
  (WR)x16`): own-scoped counters change nothing; zero-trip loops anywhere add caller cost (position-independent): 4 pins
  W cut +1 pair, 16-18 pins `R x7 (WR)x18`, 19+ pins move the ReadInt cut (`RRRR S B ..`); with one dead WriteInt local the
  R cut moves at 8 pins. The target (R cut kept, W 4 sites earlier) needs a smaller caller and a larger WriteInt at once.

## 2026-11-11 pin pass (counter_scope_search.py pinsweep, codegen-recipes item 94)
* **TerUtils AddPolarIce 0x5074b0 MATCH** (437 bytes, 154 -> 0): the m_data + m_sizeX * y operand order and the lat == 85 ecx/edx tie
  follow the IL-local count; every count not divisible by 4 matches (top or end). Kept one zero-trip pin on the brace line (ordinary
  FITTED, item 82); every O/S/F scoping of its four loops (20 labels) and a `unsigned char c` local in the first branch: no effect.
  TerUtils 17 -> 18/20.
* gameinfo (calibration: SaveCareerSection without GI_SCS_PINS reproduces item 92, end 23/24 and top 24 MATCH): ResetPatrolState,
  UpdateRenownInPatrol, EvolvePlayerRank, CheckDamageStatus: one outcome for every count 0..120 at top/end/brace; Serialize: pins only
  move its inline cuts (item 92). Counter labels x pins (every O/S scoping and F pair of their loops: RPS 10, URIP 2, CDS 17
  labels, x counts 0..16, 20..120 step 6 x top/end/brace, all three in each compile): one outcome per function, URIP only worse.
  So these four are not IL-local-count ties at any scoping; EvolvePlayerRank has no loop.
* Screened, no MATCH: Sea Gauss, CSeaFoam::Update (lines mode, 7 bytes best), CSeaWaves::Update (+8 identical instructions, positional
  unchanged); scene SetupSky, CGameSim::Message; TerrainMaps ctor; Env GetType (lines); WaterObject SetupShaders, Render (lines); Terrain
  UpdateNormals; font ComputeLines; Locations Place.

## 2026-11-11 pq1 pass (pinsweep `lines` mode, codegen-recipes item 94)
* Sea CSeaWaves::Update 0x504b30 (47 statement lines), CSeaFoam::Update 0x505240 (54) and Gauss 0x504800 (5) x counts 1..4, 6, 8,
  12..24 step 4, 32, 40 (648 variants, all three per compile): best 546 / 7 / 3 bytes (Update -1 byte only, base positional 547);
  no MATCH; pins at three of Update's lines shrink it to 875 bytes at every count (a different unroll/inline outcome, not kept).

## 2026-11-11 tc6 pass (hA, codegen-recipes item 102: per-arm bodies / duplicated original code)
* Locations CLocations::Load 0x50d420 **MATCH** (752 -> 759): both grid stores through references (`int &gx = loc->m_gridX;
  gx = ...; int &gy = ...`, FITTED, the CMineFields::Load idiom extended to gridX): sh3.exe converts lat before long and
  reloads gridX for the key. The same device in CNets::Load 0x50c6c0 (983 -> 1016 of 1015, exact 146 -> 236/315) together
  with the waypoint segment's heading written `atan2(b->m_x - a->m_x, b->m_z - a->m_z)` as the first segment's; and gy-only
  in CMineFields::AddLine 0x50c390 (794 -> 800 of 802, exact 182 -> 203/267). Open: stack slots of ux/uz vs x0/z0 (CNets).
* scene CSceneLoader::Answer 0x4da190 2476 -> 2508 of 2536 (exact 576 -> 624/764): case 2's error block as one
  `if (loaded || ... memcmp) { ...; ret = 0; } else { warnings }` with a shared `return ret` (sh3.exe `xor ebx,ebx /
  mov eax,ebx`); case 10's logs re-read `Chunk()` after each call (0x4da95d, 0x4da971, 0x4da9cb). Open: CSceneSector's
  in-class ctor is not inlined here (sh3.exe calls `__imp_??0sSectorAlignedBox` with the vptr store inline; a
  `__forceinline` in scene.h, shared, measured 2472/581 on the old base: not applied), the case 1 `h[8]` double load.
* Terrain CTerrain::Update 0x50a9c0 939 -> 968 of 983 (exact 216 -> 222/317): `CTerrainSector **s = m_sectors` in the
  sector search (sh3.exe holds the array in ebp). Open: the not-found exit jumps straight to Build in sh3.exe; i in
  memory shared with the row loop (an `int i` for both: no change).
* SunHalo Update 0x503ce0 834 -> 836 of 848 (exact 124 -> 131/248): `vw` / `vh` locals for the clamps.
* Measured, not kept: UpsampleHeights 0x507670 (the 4x4 ctrl copy written out: 1044 of 1035, exact 50 -> 51, n 135 -> 106;
  sh3.exe copies with integer moves only), font ComputeLines (per-arm `prev = ch; c.Next()` and `m_lineCount` spellings
  canonical), TerrainMaps ReadData / ReadRaw, CTerrainSector ctor (`n + i` canonical), DrawMuseum top/bottom sums
  (array / pointer forms), CNets ftol order forms (z before x canonicalised), gridY-first stores (CNets 974/181, not kept:
  store order differs).

## 2026-11-12 tc7 pass (caller): scene.h CSceneSector ctor
* scene.h's in-class `CSceneSector(sObject*, sRuntimeInstance**)` is now `__forceinline` (FITTED): sh3.exe inlines it into
  CSceneLoader::Answer 0x4da190, /Ob1 calls it out of line. Answer 2508 -> 2520 of 2536 bytes, exact 624 -> 628/764, n 122 -> 118
  (hdrprobe.py first). Only scene.cpp uses the class (SunHalo/Terrain and the other projects that include scene.h do not), so the
  header change touches no other code; sh3recheck scene/SunHalo/Terrain and the full recheck: 0 losses.

## 2026-11-12 tc8 pass (caller): GameInfoSensor span
* FindNetObject / TargetRange are non-static inlines (FITTED: a `static inline` leaves a local COMDAT): the object span is now
  0x5016e6 (inside 0x5016f0; was 0x501736). 36/36, code unchanged. Order still breaks at 0x500e80, 0x500eb0, 0x500c30, 0x500c20,
  0x5011d0, 0x5010e0: the TObjectCreator GetCreator/GetName sit at the head of sh3.exe's object (after the two runtime-class
  GetClassIDs), the open creator question of SaveMsgs/MisNet/NetSession (cl-emission-order.md "Template members").

## 2026-11-12 tc9 pass (caller): GameInfoSensor creator order (measured, not kept)
* Probes (re/experiments/tieclass/ordprobe.py) of codegen-recipes item 106: ctor + GetCreator + GetName of
  TObjectCreator<CGameInfoTorpedo> as explicit specialisations before line 7 give sh3.exe's head; with the client operators
  written after the header (KERNEL_DEFER_OPERATORS), late calls in ctorL..AttachToTarget and a two-level late call in
  Serialize the order breaks go 6 -> 2 (left: ??_G TObjectCreator must be the last in-place function, before the adjustor
  thunks, while its anchor is the head ctor; ??_GCGameInfoMonitoringSensors after AttachToTarget). Not kept: the head ctor
  emits the creator vftable first, sh3.exe has it at 0x52ff70 after the two classes' vftables (wrong mechanism).

## 2026-11-12 ord10 pass (caller): GameInfoSensor emission order (applied, fullcheck OK)
* game/GameInfoSensor.cpp now passes fullcheck (36/36, order = address order, span 0x5016ed inside 0x5016f0; .rdata = sh3.exe's
  0x52fe20..0x52ffd4). Devices (FITTED, no code, codegen-recipes item 108): item 107's GetCreator/GetName specialisations + dead
  references in Init; the runtime-class names as default ctor arguments (natural); KERNEL_DEFER_OPERATORS with EngOperators.h after
  the header; TObjectCreator<..>::operator delete and ::CreateObject specialised (CreateObject with IMessageNet.h's literal
  file/line 285); late inlines by depth: GIS_Late (ctor(list)..AttachToTarget, Clone MS, CreateInstance MS), GIS_Late2
  (~CGameInfoMonitoringSensors), GIS_M2 (CreateInstance T, a class operator delete of CGameInfoTorpedo, Serialize). The header
  devices are behind `GIS_EMIT_ORDER` (defined only by GameInfoSensor.cpp) on the class's former blank lines 34-40; `__LINE__`
  users 44/64/94/105 unchanged, line counts unchanged. `Name/**/(` in the specialisations keeps sh3match's first-`Name(` binding
  on the annotated lines. Full sh3recheck 144 TUs 0 losses; src/tests/game/GameInfoSensor 14/14; vftable_check 0.

### pb22 pass, 2026-11-12 (helper hT; TerrainMaps 7 -> 8)
* **CTerrainMap::ReadRaw 0x506080 MATCH** (516): `buf[j * w + i]` instead of `buf += w`, the counters incremented before the
  next source row/column is computed (`i++; col = i * zoom / m_scale + x0;`), the ax/ay accumulators removed: cl's strength
  reduction then gives sh3.exe's induction variables after the loop guards and the push of ebp around the loops only. Same values.
* ReadData 0x506330 closer (874 -> 893 of 912, exact 89 -> 96/299): FloorDiv written out at each use (helper removed),
  `int sy = *outY;` after the row computation. Left: sh3.exe divides top by 200 twice (no shared division), `this` in ebp
  before the loops only. CTerrainMaps ctor 0x506b60: the m_buffer store before memset's `xor eax,eax` is unmoved.

### pb23 pass (helper hT2), 2026-11-12 (TerrainMaps 8 -> 9)
* **CTerrainMaps ctor 0x506b60 MATCH** (282): `s_pTiles` is not static (`CTerrainTiles *s_pTiles;`). Evidence: sh3.exe
  reloads it (`mov ecx,[0x62fc94]`) after the byte store of ReadData's column loop, which cl only does for an object
  whose address may escape; with that linkage the ctor's m_buffer store lands before the memset's `xor eax,eax` as in
  sh3.exe. No code or behaviour change; the dtor stays MATCH.
* ReadData 0x506330 closer (893 -> 882 of 912 bytes, exact 96 -> 194/299, n 80 -> 54): `FloorDiv` back as an inline
  returning one value (`q * b != a ? q - ((a >> 31) & 1) : q`: sh3.exe stores each tile coordinate once at the join),
  the row/column loops as `while (r < sizeY - 1 && y < h)` / `while (c < sizeX - 1 && x < w)` over counters j = sy /
  i = sx (`r = j * zoom / m_scale + row`, `buf[y * w + x]`): cl's induction variables j*zoom, i*zoom and buf + y*w start
  after the guards as sh3.exe's; `xStart`/`y` set before j/r. Same values (old/new bodies compared on 20,000 random
  calls in a scratch harness). Left: sh3.exe recomputes top / 200 after the *outY store (remainder by magic multiply; ours
  pairs `%`/`/` into one idiv; `top - top / 200 * 200` gives magic but CSEs the quotient: 898 bytes, n 48), subtracts
  `tLeft * 120000` (ours `imul -120000 / add`, every spelling canonicalised), `this` in ebp before the loops, row in
  outY's slot. Line count 314 -> 307 (no `__LINE__` users; annotations checked by script).

### pb25 pass, 2026-11-12 (caller): TerUtils GetHeight and GetMapSquare's body
* **GetHeight 0x507f70 closer** (307 of 315, raw 80 -> 59, exact 58 -> 82/99): sh3.exe's frame (0x10, lat in a dead slot) needs the
  six out-parameters of GetMapSquare 0x4bc480 not to escape, i.e. TerUtils' compile had GetMapSquare's body (re/experiments/tieclass/
  framescan.py lead; a dummy body that only writes its out-parameters gives the same frame). TerUtils.cpp now defines it `inline`
  (MissionGenerator.cpp's body and FastFloatToInt as FastFloatToIntT, one line in place of the declaration; `#include <math.h>` on
  the blank line 10: line count and the `__LINE__` lines unchanged); MissionGenerator.cpp's definition is `inline` too (no code
  change; one ANY COMDAT for the link). Left: h2 / h3 kept on the x87 stack past their last use and popped with `fxch; fstp st(0)` in
  both returns (8 bytes): `double h1/h2/h3`, a join variable: no.

### pb33 pass, 2026-11-13 (caller): scene SetupSky
* **SetupSky 0x4d6dd0 closer** (exact 235 -> 237/239, raw 101 -> 11): the default block's colour stores through `SetVector` (Terrain.cpp's inline, defined on the line after VecDiff) give sh3.exe's schedule (m_fogAbove.start before
  the shared 1.0f load, `lea ecx, m_water` before the last store). Left: the ColorToQuat IAT load two stores later in sh3.exe (codegen-recipes item 124). scene.cpp 1732 -> 1728 lines, no `__LINE__` user, anncheck 0.

fableB2 pass (2026-11-15): WaterObject 22 -> 23/26 (SetupShaders 0x5022c0: c12's x/y/z through the inline `SetVector`), scene 43 ->
45/47 (SetupSky 0x4d6dd0: `VecCopy` for the first three sea fields; CGameSim::Message 0x4d9eb0: the GetTimeCompr call in a comma
expression, FITTED), Env 10 -> 11/11 (GetType 0x50b020: the per-degree counts as float locals), gameinfo 151 -> 152/156
(UpdateRenownInPatrol 0x4e25f0: `double bonus` in the second block). Sea SeaFFT / SeaFFTInv closer (176/207, 180/206; still DIFF).
Mechanisms: codegen-recipes items 154 (ambiguous stores) and 155 (the x87 copy node 269). Stopping records: re/progress/diff_classes.md,
fableB2 section.

fableB3 pass (2026-11-15): Terrain 35 -> 36/38 (CTerrainSector ctor 0x509230), WaterObject 23 -> 24/26 (CWaterObject ctor 0x501870);
codegen-recipes item 157.

fableB4 pass (2026-11-15): Terrain 36 -> 37/38 (CTerrain::Update 0x50a9c0, 983 bytes: the class's inline `GetSector` / `DistX` with
by-value parameters, `i` re-used for the row loop, the row computed inside the column loop, the position through a local vector
and `VecCopy`), SunHalo 10 -> 11/12 (CSunHalo::Render 0x503940, 918 bytes: the vertex colour as a Quat member (`sColorPoint`), a
double scale factor, `cosf` / `sinf`, u, v, su, sv written out in every vertex, the angle in two statements). CSunHalo::Update
0x503ce0 closer (196 -> 244 of 248 instructions at the original size: both extents as `__min(..)` reduced in place); WaterObject
ComputeHorizon 0x502930: `found` first and the tile offset kept in pos[0] / pos[2] (sh3.exe's frame slots), still DIFF (three
induction variables). Current counts: ConfigureMan 5/5, Env 11/11, GameInfoSensor 36/36, Locations 41/44, Sea 12/16, SunHalo 11/12,
TerUtils 19/20, Terrain 37/38, TerrainMaps 9/10, WaterObject 24/26, font 18/20, gameinfo 152/156, scene 45/47. Mechanisms:
codegen-recipes item 161; open DIFFs with a reachability estimate: re/progress/diff_classes.md, fableB4 section.
