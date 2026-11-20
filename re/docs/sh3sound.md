# SH3Sound.act: whole-file rebuild from source (first pass)

`SH3Sound.act` (73,728 bytes, 11 exports; target `E:\SH3\vanilla\steam\SH3Sound.act`, because the GWX
copy carries the Stiebler 4C hook) is rebuilt from source with the recipe of
[eventcamera.md](eventcamera.md): compiled source plus import libraries and the CRT, no original
bytes. Every function of the plugin is reconstructed.

* **Source:** `src/silenthunter_root/silenthunter3/src/SH3Sound/`, 13 TUs in link order:

  | TU | `__FILE__` | classes, runtime class names |
  |---|---|---|
  | `SdAirplane.cpp` + `SdAirplane.h` | attested (h: Clone line 31; cpp: CreateInstance line 17) | SdAirplane "AirplaneSound"; `Clamp`, `Map` |
  | `SdAlgo.cpp` | name not attested | Gust ctor/Update, NextSoundFrame, RandomRange; .data frame counter, music volume, fade table |
  | `SdAmbient.cpp` | attested (320-329, 354, 380) | SdAmbient "AmbientSound", SdAmbientVol "AmbientVolume" (property tree), sound helpers, the shared environment globals |
  | `SdDetect.cpp` + `SdDetect.h` | attested (20, 47, 63; h: 30) | SdDetect "SonarSound" (active sonar pings) |
  | `SdMenu.cpp` | not attested | SdMenu "MenuSound" (the 35 interface sounds, .data table) |
  | `SdMusic.cpp` | attested (116, 124, 464) | SdMusic "Music" (music.cfg states, worker-thread track loader, gramophone) |
  | `SdProxyStop.cpp` + `SdProxyStop.h` | attested (16, 23-24, 100; h: 24) | SdProxyStop "SoundProxyStop" |
  | `SdShipCtl.cpp` (+ `SdShipCtl.h`, not attested) | attested (27-28) | SdShipCtl "ShipSound" |
  | `SdSpeechCtl.cpp` | attested (18) | SdSpeechCtl "Speech" |
  | `SdSplashWave.cpp` | not attested | SdSplashWave "SplashWave" |
  | `SdSubCtl.cpp` | not attested | SdSubCtl "SubmarineSound" |
  | `SHSound.cpp` | not attested | SHSound "SHSound" (root controller), CreateSoundSource, MessageAll |
  | `SonarCtl.cpp` (+ `SonarCtl.h`, not attested) | attested (25, 65) | SonarTarget, SonarCtl (hydrophone), FindSound |

  `SdCommon.h` (name not attested) holds the Sound.act interfaces used through vtables
  (`SoundSource`, `ISoundMgr`), the finder classes, `CListLink`, the shared globals.
  An empty `Placeholder.cpp` is the 15th C++ object of the Rich header (13 TUs + CRT + it); the
  third pass's fitted StdAfx.obj stood there briefly and was reverted (see "Third pass").
  `build.json`: `/O2 /Ob2 /MD /W3` (Ob2 established: Map inlines Clamp, Gust::Init inlines
  RandomRange), `PROPERTY_NOINLINE_CSTRPROP_CTOR`, `/I ../Utils/` (`__FILE__ ../Utils/TRuntime.h`).
  `__LINE__` placement is kept with `//@@PAD N` markers and `re/tools/ss_pad.py`.
* **Current state (2026-11-10, ss5 pass):** sh3match **182/192**, relink **45,873** differing bytes, ICF 2/21
  groups wrong in the audit (one of them was hidden before); see "ss5 pass" at the end. The numbers below are history.
* **Function check:** sh3match `// FUNCTION: SH3SOUND 0x...`: **141/167 match** (2026-10-28
  BeforeRender fix; second pass 140, first pass 110/163): SdAirplane 5/9, SdAlgo 4/4, SdAmbient 12/15, SdDetect 9/10, SdMenu 11/11,
  SdMusic 11/13, SdProxyStop 11/11, SdShipCtl 9/13, SdSpeechCtl 11/12, SdSplashWave 8/8, SdSubCtl
  10/15, SHSound 16/20, SonarCtl 24/26.
* **Rebuild:** `python re/tools/relink.py re/layouts/sh3sound.py`: **49,711 differing bytes**
  (the third pass's fitted StdAfx.h gave 47,253 and was reverted, 2026-10-29; 48,717 before the BeforeRender fix, first pass
  50,138), same size. The fix made
  SdDetect::BeforeRender 15 bytes instead of 5; its new ICF key reorders the qsort and the two
  identical SdAirplane `GetClassID` copies now keep the *first* one as survivor (.text+0, the
  original keeps 0x10001050), which shifts SdAirplane's code by 16 bytes. Same size otherwise; Rich header, section table (names, RVAs, raw sizes), import
  directory (DLL order, names and hints) and export names identical.
* **Test:** `re/tests/test_relink_sh3sound.py` (byte identity expected failure).
* **Ghidra export:** `re/analysis/SH3Sound/` (Ghidra misses most vtable-only functions; use
  `ss_funcs.py`/`ss_dis.py`).

## Findings

* Link order: kernel32.lib must follow property.lib (import directory Kernel, property, KERNEL32,
  ...); `strcmpi` (OLDNAMES) gives the 105/2067 alias object of the Rich header.
* `FindSoundSource` (0x10006f20) is a `static` function (declared in SdCommon.h), compiled into SdAmbient.obj and
  SdSubCtl.obj with cl's register calling convention for internal functions (object in eax); the
  linker folds both copies (ICF survivor in SdSubCtl). It matches as written. Since the ss4 pass it is
  defined at the end of both TUs, after its users (see "ss4 pass").
* `RandomRange` is out of line in SdAlgo.cpp but SdAmbient inlines its own copy (`RandomRangeInl`):
  the constants show `(float)(Random01() * (double)(hi - lo)) + lo` folded per call.
* SdAirplane/SdAmbient/SdShipCtl/SonarCtl have user-declared empty virtual destructors: their `??_G`
  store the class vptr (without them the `??_G`s fold into one ICF survivor and .text is 0xc0
  short).
* `.data` 0x10f940 = 0xBB40E64E is the CRT security cookie, not program data.
* Sound.act's objects are only used through vtable slots: `SoundSource` (sController + [14]..[26]:
  Play [15], [16]/[17], SetVolume [18], pitch [21], GetPosition/GetLength [25]/[26]) and the
  "SoundMgr" class ([9] Action, [11] Reset, [12]/[13] Set/GetVolume, [15] SetParam, [18] Load,
  [19] GetStats). Game messages to Sound sources: 1 play/stop, 2 volume, 3 pitch, 6/8 pause/refresh.

## Second pass (2026-10-28): what fixed what

Function bodies (all checked with sh3match and `ss_try.py`):

| function | fix |
|---|---|
| clamps | The original clamps with a ternary macro form (`v < lo ? lo : v > hi ? hi : v`, memory operands re-read); the out-of-line `Clamp()` exists too and is called elsewhere. SetVolume, Gust::Init, FadeCurve and the SdAirplane wind clamp use the inline form. |
| constant folding | cl folds `x * (1/11) * 0.18` into one constant; the original's two `fmul`s need a temporary (`t = (v - 4) / 11; t * 0.18 + 0.82`). Same in SdAmbient::Action and SdShipCtl::Action (prop pitch, sinking hydrophone volume). |
| SdAmbient ctors | the loop sounds are a member struct `AmbientSounds m_Snd` with an inline ctor (count 8, null pointers): the original stores them before the Gust member's ctor call. |
| SdAmbient .bss | names chosen with `clorder.bucket`: `g_bCameraAboveWater` and `g_bUseHydrophone` give the original order Env, EnvOld, CameraAbove, CameraBelow, WindSpeed, Hydrophone (0x1000f964..0x1000f974). |
| SdAmbient::Action | `AmbientName names[8]` with an empty entry 0 (frame 0x40c); the environment is computed in a local; `SetVolume` stays a call (`__declspec(noinline)`, an approximation: cl otherwise inlines the call with the constant 4). |
| SdAmbient::BeforeRender | `char text[0x100]`; Gust::Update is inlined there (but called in Action); the curve starts at `m_Keys[0].val`. |
| Gust::Get | single exit; `!(t > 999) && !(t < 0)`; `m_fTime -= m_Keys[m_nKey++].dur`; if/else on `m_nKey >= m_nKeys - 1`. |
| SdAmbientVol::Action | camera factor assigned to `dt`, then `dt = (sel * 100) * dt`; `t[1] >= level`. |
| SdDetect, SdProxyStop, SonarTarget | SdDetect's `GetClassID`/`IsKindOf`/`Recalc`/`BeforeRender` are out of line before the ctor (emission order). The destructors are `__forceinline`: their `??_G` holds the body and there is no standalone copy. SdProxyStop's ctor takes `(list, id0)`; its BeforeRender semantics were inverted (a sound of the same category within 1.5 units is stopped, otherwise the controller registers itself). |
| SdMenu | `case 1: return 0;` keeps the switch split at 1; `PlaySoundSource(SoundSource *, bool, bool)` and `SoundSource::Play(bool, unsigned char)`; signed index loop for the name search; `g_aszMenuSounds[i][0]` test. |
| SdMusic | FadeCurve is a separate (not inlined) function with the ternary clamp; GetState rewritten (`return m_nNewState = K` versus `m_nNewState = K; return K`, `deep ? 4 : 3`); Message case values 4/5/6 were permuted; Switch: `m_bNewTrack && m_pTrack && !strcmp` then a second `if (m_bNewTrack)`, `music ? 5 : 1`; StartLoad: `double r = Random32() * 2^-32; (int)(r * n)`; Action: one function-level `char key[0x100] = ""`, 0-based track loop, Create/Reset through locals, `GetState()` result unused; ~SdMusic frees through a `MusicState *` local. |
| SdShipCtl::Action | unrolled sinking stops; low-detail branch first; `do ... while (again--)`; a separate `float v` for the sinking volume (cl then packs it, `top` and `changed` into the dead `dt` slot); `char text[0x100]` in BeforeRender. |
| SonarCtl | ctor zeroes `m_vDir` through a pointer; Turn: `else if (b >= 360)`; copy-ctor store orders; SonarTarget::Action init branch first. |
| SHSound | CreateSoundSource: `if (!cls) return 0;` before CreateInstance; it is never inlined in the original (`__declspec(noinline)`, approximation); Action re-reads `m_pOwner` after the IsKindOf check. |
| SdSubCtl::IsSubmerged | matrix row and t[1] read into locals first; the box corner is a `float p[3]` (right size, register differences left). |

## Findings (second pass)

* **Template members first** (still open after the third pass, see below). In SdAmbient, SdMenu, SdShipCtl and SdSubCtl the original emits the
  `TRuntime<...>` members (IsKindOf, GetRuntimeClass, GetClassID, `??_G`) *before* source functions
  that cannot be deferred (SoundPlay references nothing). With cl 13.10.3077 the template IL always
  goes to the end of the TU: explicit instantiation (`template class`, per member) at the top,
  out-of-class template member definitions and a PCH (`/Yc` + `/Yu`) do not move it (`ss_exp.py`
  experiments). LTCG would explain it, but the Rich header has 15 x 96/3077 and no 100/3077
  (LTCG) objects. Open.
* **CreateSoundSource's local static** (`.bss` 0x1000fa9c, guard 0x1000faa0) sits *before*
  SHSound's globals (g_pListener 0x1000faa4, g_bShowSoundStats 0x1000faa8, g_pSoundIni 0x1000faac,
  rtClass 0x1000fab0). A function-local static's section follows its own object's main .bss
  (codegen-recipes item 9), so CreateSoundSource may be the last function of the *previous* object
  (SdSubCtl.obj). Not tried.
* **ICF.** With the corrected sizes SdAmbient's copy of the static FindSoundSource now survives
  (the original keeps SdSubCtl's) and the CRuntimeProps `??_GRuntimeClass` group survivor moved out
  of SdAmbient, so SdAmbient.obj is 96 bytes long although each of its functions has the original
  size. An mt_icf-style model fails on this link ("object COMDAT keys differ from the link
  array"; the two static FindSoundSource copies share one name).

## Residue (48,717 bytes at the second pass; 49,711 since the BeforeRender fix)

* ICF survivors, from `icf_want_from_image.py sh3sound` (another agent's audit, 2026-10-29):
  21 groups, 7 wrong and 2 undecided.
  * The `??_G` RuntimeClass group: the original keeps `TRuntime<SonarCtl>::RuntimeClass`'s,
    0x10008e40.
  * The two `??_G TRuntime` groups.
  * The GetClassID pairs of SdMenu, SdMusic, SdSpeechCtl and SHSound.
  * Undecided: BeforeRender and FindSoundSource.

  The GetClassID pairs probably follow the template emission order.
* **ICF survivors (FITTED), 2026-11-03.** Audit before: 6 wrong, 4 undecided (21 groups). No single
  model edit fixes all six (`icf2_search.py sh3sound --search --moves`). Per group (`icf3_search.py
  sh3sound --only REGEX --single`: drop one dead COMDAT, move one dead COMDAT inside its object, add
  one relocation-free dead COMDAT): a 5-byte relocation-free dead node at .text position 247, the
  **first node of SHSound.obj**, gives the original's survivors of three groups at once (the GetClassID
  pairs of SdMusic, SdSpeechCtl and SHSound) and keeps every right group right.
  * Kept: `IcfFitSHSound(int a) { return a; }` on line 1 of SHSound.cpp (`// FITTED`; line 1 so no line
    number moves; replaced on 2026-11-10 by the two nodes of the ss4 pass). Audit after: **3 wrong** (the `??_G TRuntime` groups of SdMusic and SdSpeechCtl,
    the SdMenu GetClassID pair), 4 undecided, 0 ORDER; SHSound.cpp stays 16/20.
  * Residue 49,711 -> 49,729 (+18): the three survivors now sit at the original's positions, which
    moves the code between each pair's two copies by 0x10 against our other (unfitted) shifts. No
    visible function changed order.
  * With the node in place no further single edit fixes any of the three remaining groups. Other
    per-group fits: drops of dead `??1TRuntime<...>`/`??1RuntimeClass` (SdShipCtl, SdSpeechCtl,
    SonarCtl, SonarTarget) or of dead inline math (`cos`, `sin`, `sqrt`) - no source form; the
    SdMusic `??_G` group has no fit at all.

* .text: SdAirplane, SdAlgo and SdAmbient end where the original's do (SdAmbient only by function
  sizes, see ICF); later objects are shifted by the ICF survivors and by the remaining size
  differences: SdSpeechCtl::Speak (370 vs 406: register pressure of the inline strcat, the
  original spills `this`), SdSubCtl::Init (-11, the name-table locals) and Action (-32),
  SdMusic::Action (-22, an x87 constant kept on the stack), SonarCtl::Action (-11). The function
  order inside the objects (template members, in-class functions) differs as above.
* **Item 20 pass (2026-11-03), nothing applied.** Speak: `this` +-1/+2, `file` +1, a `bool` for the
  environment test, a `SoundSource *` for Play change nothing (ours puts `this` in ebp and avoids
  esi around the inline strcat's `rep movs`; the original takes esi and spills it, 0x204 frame).
  SonarCtl::Action: ours keeps `dir` in edx across the same-TU `RotateVector` (cl knows that callee);
  `inline RotateVector` (not inlined) gives the original's edi, but the cached 0 in ebx and the loop's
  `l` in ebx do not follow (+1..3 references of `l` tried), so it is not applied. SdAmbientVol
  Action/copy ctor and SdShipCtl differ in eax/ecx/edx only (outside item 20).
* Scheduling or register ties that keep a function DIFF at the right size: SdAirplane Init/Action
  and copy ctor, SdAmbientVol copy ctor, SdShipCtl ctors, GetState (block placement). SdDetect
  BeforeRender (a dead `target`/`m_nCount` load) now MATCHES with
  `if (target) *(volatile int *)&m_nCount;` (FITTED: the original spelling is unknown).
* IAT order inside Kernel/property/MSVCR71 (follows the objects' symbol order).
* `.data` virtual size 0xc0c vs 0xc08, `.rdata`/`.reloc` virtual sizes; the `""` literal of
  SdShipCtl::BeforeRender is placed differently.
* sh3match labels: the binder still names some DIFF rows after a stranger although the annotated
  function is defined 1-3 lines below: 0x10003ec0 is reported as TRuntime<SdMusic>::IsKindOf
  (GetState is the function), 0x10003060 as SdDetect::Clone (BeforeRender). Before the fixes also
  0x100022b0 (SetVolume shown as a Clone) and 0x10006340 (Speak shown as ~SdSpeechCtl).

## Third pass (2026-10-29): precompiled header, template order, CreateSoundSource

* **Under `/Yu` the template block is not pinned to the end of the TU.**
  * A scratch SdAmbient compiled with SdCommon.h in a PCH (`clemit.py explain --pch`) emits
    Random01, CSoundFinder and CObjectSweep (PCH inlines) between SetVolume and BeforeRender.
  * The SdAmbientVol `RuntimeClass` ctor specialization goes with the template instances.
  * c1xx merges PCH inlines and template instances into the IL at content-dependent positions
    (cl-emission-order.md, "Head-node `_Buynode()`").
* **The PCH does not reproduce template-first.**
  * SdAmbient: the original emits the `RuntimeClass<SdAmbientVol>` ctor first (0x100017a0), then
    the TRuntime members, the property `??_G`s and CObjectSweep::Message, and only then SoundPlay.
  * The attested lines (ctor 320-329 < copy ctor 354 < Action 380, at the end of the object) make
    a source order with the ctor first impossible. So in the original the source functions before
    line 320 (SoundPlay..BeforeRender) are end-phase functions, or their IL comes after the ctor's.
  * SdMenu: the TRuntime members (0x10003610-0x10003650) come before `MenuSounds()` (0x10003660),
    which references nothing and so cannot be deferred: their IL must come first.
  * No PCH content tried does that. Tried:
    * `ss_relsearch.py`: about 90 relinks over the include list (stdio, string, Kernel with or
      without deferred operators, property, TRuntime, SdCommon, windows, math, fvec/dvec, Utils,
      FileManager, the TU headers, 50-300 synthetic inlines);
    * a per-TU leave-one-out;
    * the PCH plus an explicit instantiation right after SdMenu's class.

    `clemit explain --image` still shows SdMenu's members after Message and SdAmbient's after its
    source functions. Template-first stays open.
* **Reverted 2026-10-29 (coordinator decision): we keep only fits that reproduce the original's
  structure; this gain came from reordering that does not match it (error cancellation).**
  What was tried: StdAfx.h for SdAmbient, SdProxyStop and SdSubCtl.
  * Contents: `<stdio.h> <string.h>`, `KERNEL_DEFER_OPERATORS` + Kernel.h, property.h, TRuntime.h,
    SdCommon.h. The users include EngOperators.h after it, and both includes sit on what were
    comment lines, so no `__LINE__` moves.
  * 49,711 -> **47,253**. In the scratch search, with the PCH in all TUs: 47,989. Leaving
    SdProxyStop or SdSubCtl out costs about 1.5 KB each; SdDetect is 600 bytes better without it;
    the other TUs come out identical either way.
  * The gain comes from reordered functions (SdAmbient now emits SoundPlay..SetVolume and
    BeforeRender ahead of the deferred constructors), not from the original's structure.
  * sh3match stays at 141/167.
  * StdAfx.obj replaces Placeholder.obj in the Rich header. The layout switches to `/Yc`/`/Yu`
    when the project has a StdAfx.cpp.
* **CreateSoundSource as the last function of SdSubCtl.cpp** (the `.bss` hint), tried on a
  scratch copy:
  * as a plain function: 49,641 (-139). Defined last in the TU it is not inlined into
    `SdSubCtl::Init`, and it matches without `__declspec(noinline)`. With `noinline`: 49,738.
  * Not applied, because the structure contradicts the original. Init calls it four times
    (0x10007361..0x100073df). A later in-TU definition defers Init behind it, so ours emits it
    before the template members and Init, while the original has it after Action (0x10007bb0,
    followed by PlaySoundSource). That fits SHSound.obj beginning with it, as now. The local
    static's `.bss` position stays unexplained.
* **Tools:**
  * `ss_scratch.py`: scratch copy with sibling junctions, `SH3SOUND_PROJECT` override.
  * `ss_relsearch.py`: PCH include-list search, `eval`/`search`/`write`, `--tus`. The scratch
    name is padded so that absolute `__FILE__` strings keep their length.

## Tools

`ss_funcs.py` (inventory incl. vtable-only functions), `ss_dis.py` (annotated disassembly),
`ss_vtables.py` (vftables, call graph), `ss_pad.py` (`__LINE__` padding), `ss_sizes.py`,
`ss_mapsizes.py` (function sizes vs original); `an_diff.py sh3sound` (sections, IATs).
Second pass: `ss_try.py` (source variants of one function compared with the original: size,
ratio, differing instructions), `ss_layout.py` (original function starts next to the bound
symbol's address and size in the relink), `ss_order.py` (a TU's COMDAT emission order with the
original addresses), `ss_exp.py` (compile a scratch .cpp with SH3Sound's flags, optional `--pch`).

## Fitted, not recovered

* `IcfFitSdAirplane()` and `IcfFitSdProxyStop()` (line 1 of SdAirplane.cpp and SdProxyStop.cpp, dead,
  `// FITTED`): two relocation-free 6-byte COMDATs (`mov eax, 2000; ret`, the key of a GetClassID), the first
  node of each object. Together they give the original's survivors of five groups and keep every other
  group (ss4 pass). They stand for an unknown difference in the original's dead COMDATs, most likely
  GetClassID-shaped (0, 6) nodes. They replace `IcfFitSHSound()` (SHSound.cpp line 1, 2026-11-03), which
  is removed.

* `SdDetect::BeforeRender` (0x10003060): `if (target) *(volatile int *)&m_nCount; return true;`. The
  original performs a dead load of `[ecx+0x64]` when `target` is set; any volatile read reproduces
  the bytes. The original spelling is unknown.

* The host class of `NextSoundFrame` (SdAlgo.cpp, 0x10001730): the original's only caller,
  SdAmbient::Action, passes `ecx = this`, so it is a member function. It is declared as a member of
  SdAmbient, with a one-member local `class SdAmbient` declaration in SdAlgo.cpp. The real class is
  unknown. The free declaration in SdCommon.h is kept, unused, so that no TU's symbol ordinals move.

## literal_scan pass (2026-11-04)

`tools/literal_scan.py sh3sound`: 8 -> **0** suspects (and 0 informational). SdAirplane::Action: 9.549297f
(0x4118c9ec, not 9.5493f). SdSubCtl::Action: `1.0f - 0.61f * ((depth - 2.0f) * 0.25f)` and
`(1.0f - 0.97f) * ((depth - 2.0f) * 0.25f)` (cl folded the 0.25 into the second factor). SonarCtl: Action
`1.57079625f - 0.00555555569f * (m_fBearing * 3.1415925f)`, BeforeRender `(1.0f / 30.0f) * (i * 6.283185f)`
and `0.0055555557f * (m_fBearing * 3.1415925f) + ang[0] + 1.57079625f` (the original's pi constants are
0x40490fda / 0x3fc90fda / 0x40c90fda; BeforeRender 26% -> 94%). Residue 49,729 -> **49,418** (RESIDUE_MAX).

## gap2 annotations (2026-11-04)

`tools/gap2_unannot.py` over every TU; 25 exact matches annotated (appended at the end of each TU, so no
line moves), all MATCH in sh3match: SdAirplane IsKindOf/Clone, SdAmbient's TRuntime IsKindOf/Clone/
CreateInstance of SdAmbient and SdAmbientVol, `CObjectSweep::Message`, `CSoundFinder::Message` (SdCommon.h
inlines; SdSubCtl's copies are folded into SdAmbient's), the `??_G`s of SdAmbientVol and SdDetect, SdDetect's
Clone, SdMusic's TRuntime members, copy constructor and `??_G` 0x10004830 (the ICF survivor: SdMenu's and
SHSound's `??_G` fold into it; annotated in SdMusic, whose range holds it), and the `$E` initializers of
SdAmbient, SdMenu, SdMusic, SdSplashWave and SHSound.  sh3match 141 -> **166** of 193 (`MATCH_MIN` 166);
whole-file residue unchanged.  Note: a scratch copy (tools/ss_scratch.py) gives Clone/CreateInstance a
false DIFF, because headers included relative to the TU get the scratch path as `__FILE__`.

## cbp pass (2026-11-04): /Yu re-test by emission order

`tools/cbp_relsearch.py SH3Sound sh3sound search` (order first, then residue) and the earlier variants. The order
never improves: 53 of 192 functions out of place in the baseline and in the best candidate, 54 with
TRuntime.h/SdCommon.h or math.h/Utils.h. The residue gains come without any order gain:
* `<string.h>` + Kernel.h: 48,564 against 49,468;
* the third pass's list: 47,762.
This confirms the 2026-10-29 revert (pch-survey.md, "cbp pass"). `layouts/sh3sound.py` now leaves `/Yu` to
sh3match when build.json has a `"pch"` block.

## sss pass (2026-11-09): sizes, logic fixes, .bss

Relink **49,418 -> 47,253** (RESIDUE_MAX), sh3match **166 -> 170** (MATCH_MIN). literal_scan 0 suspects,
retscan 0 hits. Every change was made on a scratch copy (tools/cbp_scratch.py layout, own root) and
measured scratch against scratch (the scratch copy reads 50 bytes higher: relative `__FILE__` contents).

| function | result | what the original does |
|---|---|---|
| SdSpeechCtl::Speak 0x10006340 | **MATCH** (370 -> 406) | `m_nCur = 1 - m_nCur` only inside `if (*v)` (the retscan "returns 0" was the eax = 0 of that skipped path; Speak stays `void`); `bool underwater = g_nAmbientEnv == 3;` before the priority store; `strcat(strcat(path, file), ".ogg")[0xFF] = 0` (the second strcat and the `[0xFF]` use the first one's result: this is the esi pressure the item-20 pass looked for) |
| SdSubCtl::Init 0x10006fe0 | DIFF, size exact (1132 -> 1143) | **logic:** the four interior sounds are created with `(..., "", 4, true, true)` (ident `""` = 0x1000bfbf, priority 4, started), not `(0, -1, true, false)`. `m_n74` (5) counts a 5-pointer array at +0x78 (`m_pInteriorSnd`, union with the named members); "DepthCranks" is looked up through an `{index, name}` record declared after `names[]`; `SoundSource **p = &m_pSound[n->index]`; `obj` first; `&((sObject *)m_pSound[7]->target)->controllers` re-read. Left: two scheduling ties (owner load vs result store, `lea` before a push) |
| SdSubCtl::Action 0x10007460 | DIFF, size exact (1830 -> 1861) | **logic:** the mode sound gets `k * volume` (not `k`), the wake level is multiplied by the volume, `surface = rpm < 5 && depth < 7`. Engine branch first; `m_fVolume = rpm > 4 ? Map(...) : 0.0f`; inline clamp ladders (`c < .97 ? .97 : c > 1 ? 1 : c`, the wake's `< 0.4 ? 0`); `x = depth * (1/6); x = 100 - x * 30` (cl folds the two constants otherwise); `int play`; a separate `level` for the 85/100 Message (reusing `rpm` makes it address-taken and cl then CSEs `&m_fPitch` into ebx); `SoundSource **s = &m_pSound[mode]` (stops cl threading the second null test). Left: eax/ecx/edx rotations and one store placement |
| SdMusic::Action 0x10004850 | DIFF, size exact (1868 -> 1890) | **logic:** `limit = timer <= 0 && (state 5 or 6) ? MinDuration - 3 - 1 : 0; if (limit >= m_fDuration && ...)` (with the timer running the original still switches once the duration has run out), and after the keep-old block the `m_fStartTimer <= 0` test is not an `else`. Two statement pairs share a line so line 464 stays. Left: one register (eax/ecx) in the track loader |
| SdAmbient::Action 0x10002330 | DIFF, size exact (1671 -> 1679) | NextSoundFrame is called with `ecx = this` (FITTED host class, see "Fitted") |
| SetWorld 0x10007fc0 | **MATCH** (43 -> 45) | `TransformPoint` (same TU, called, never inlined) is declared `inline`: cl then assumes nothing about the callee's registers and keeps `local` in edi across the call, as the original does. Same lever as the RotateVector note in "Item 20 pass" |
| SHSound::RenderStats 0x10007d40 | **MATCH** (184 -> 188) | **logic:** the stats line prints `st[2], st[1], st[0] - st[1], st[5], st[4], st[3] - st[4], st[7] / 1024` (decoded from the push order) |
| SonarCtl::BeforeRender 0x100095c0 | **MATCH** (807 -> 794) | **logic:** the bearing adds `ang[1]` (`[esp+0x38]`; item 29's "read of the wrong variable"); `if (!obj) return true;` guard (one shared epilogue); an `int i` circle loop (signed `jl`; this also fixed the x87 operand order: the row-pointer trick was not needed); the circle table and its flag are BeforeRender's local statics |

.bss: SonarCtl.obj's main .bss holds only g_pSonarList (0x1000fac4); as file statics the 8-aligned circle
table pushed it to 0x1000fac8. As function statics (own sections, codegen item 9) the table lands at
0x1000fac8 and the flag at 0x1000fbb8. The two `template <> ...::rtClass` definitions are in the other order
(SonarTarget 0x1000fbbc, SonarCtl 0x1000fbd8, as exported).

**Why some size fixes do not lower the residue:** SdMusic.obj had exactly the original's size because
Action and GetState were 34 bytes short. They hid the wrong `??_G TRuntime` ICF survivor (32 bytes, kept in
SdMusic.obj). With Action at its size the object is 0x20 long. SdAmbient.obj is 0x60 long (FindSoundSource
kept there, the `??_GRuntimeClass` survivor 0x10001aa0 not). So ICF is now the main positional error.

ICF after the pass (`icf_want_from_image.py`): still **3/21 wrong** (the `??_G TRuntime` groups of SdMusic and
SdSpeechCtl, the SdMenu GetClassID pair), 4 undecided. The IcfFitSHSound node still helps (14/17 decided
groups right, 11/17 without it). `icf3_search --single` (also `--best 15`) finds no edit, and
`icf2_search --pairs --only ...` hit its 25-minute timeout without a result. Open: a fit for FindSoundSource
(the original keeps SdSubCtl's copy; SdAmbient.obj is 0x60 long) and the `??_GRuntimeClass` survivor 0x10001aa0.

Tried, not applied:
* GetState (12 short): the shared `m_nNewState = 1; return 1` block sits at the end in the original (three near
  `je`). No source form moves it: goto to a label at the end, an else-if chain with empty arms, guard returns.
* SdDetect::Action (8 short): the original re-tests `obj` before the platform loop and `m_pPlatform` after it.
  Ours threads both, and three loop spellings change nothing. NaN-exact condition forms gain 3 instructions,
  but the size does not change.
* SHSound::Action (6 short): the blur ramp is `if (m_fBlur < 5) { if (m_fBlur > 2) b = 1; else b = m_fBlur * 0.5f; } else b = 5.5f - m_fBlur;` (block order checked against the original), but with the other open differences the function then has 1583 bytes, pads to 0x630 instead of 0x640, and the residue rises by 1,970. Not applied until the rest of Action is closer.
* SHSound::Message (8): switch case blocks in another order; SonarCtl::Action (-3): registers and frame
  slots throughout (the item-20 case above). Not attempted further.
* Emission order (cbp_order): unchanged at 53 of 192 out of place. No cl-emission-order.md rule applies to
  the open cases (template members first).

## ss4 pass (2026-11-10): ICF, SdDetect, SHSound::Message, SonarCtl

Relink **47,253 -> 45,866** (RESIDUE_MAX), sh3match **170 -> 172** (MATCH_MIN). ICF audit **3 wrong -> 1
wrong** (21 groups, 5 undecided, 0 ORDER). literal_scan 0 suspects, retscan 0 hits, gap2_unannot no new
candidates. No shared engine header was touched. The work was done on a scratch copy
(cbp_scratch layout under `build\tmp_ss4`) and measured scratch against scratch.

**FindSoundSource after its users (structural).** In the original SdSubCtl.obj, FindSoundSource
(0x10006f20) comes after Message and after the template block (Clone/CreateInstance), and Init/Action come
last, after `??_GSdSubCtl`. In SdAmbient.obj, its only caller SdAmbientVol::Action is the last function. This
is the deferral rule: a caller of a function defined later in the TU waits for the end phase. SdCommon.h now
only declares the static function (the blank lines keep its line count). The definition is appended to
SdAmbient.cpp and to SdSubCtl.cpp, and no line moves. Effect: SdSubCtl's FindSoundSource follows Message,
and Init/Action follow the copy ctor and `??_G`, as in the original. SdAmbientVol::Action moves behind the
ctors and `??_G`s. The cbp_order count stays at 53, because Clone/CreateInstance stay last. Residue -232
(scratch). On its own this does not move the ICF survivor (FindSoundSource stays a coin flip of the qsort).

**ICF (FITTED nodes moved).** `build\tmp_ss4\ss4_icf.py` was a scratch per-group model over
icf2_search's setup. It has wants for the undecided groups too: FindSoundSource = SdSubCtl's copy,
`??_GRuntimeClass` = SdAmbient's (0x10001aa0), the BeforeRender/CSoundFinder groups, and SHSound's
GetClassID. It has single/pair/beam searches, and "realizable" adds: object starts, positions before
source-defined nodes, the end of the source block. Results:
* With IcfFitSHSound kept: no realizable single add gains a group without losing one. Only drops of
  dead nodes help, and those have no source form.
* Without it, the best realizable fit is **two dead (0 relocations, 6 bytes) nodes, one first in
  SdAirplane.obj and one first in SdProxyStop.obj** (SdSpeechCtl.obj works too, with the same residue).
  This gives 19/21 in the model. The size grid shows that only 6+6 works: the nodes act as two more
  GetClassID-shaped keys. In the real link: FindSoundSource, the SdMusic `??_G TRuntime` group (SonarCtl's
  0x10008e40) and the SdMenu GetClassID pair (0x10003650) now get the original's survivors, and every
  other decided group keeps its survivor. Only dead nodes are added, so no visible function moves.
  SdAmbient.obj is now 0x20 short (the `??_GRuntimeClass` survivor is still SdSpeechCtl's) instead of
  0x60 long.
* Kept: `unsigned int IcfFitSdAirplane() { return 2000; }` / `IcfFitSdProxyStop()` on line 1
  (`// FITTED`). `IcfFitSHSound` is removed. Residue 47,083 -> 45,915 (scratch).
* Still wrong or open: the `??_G TRuntime` Controller group (SdMenu's 0x10003910). No single edit
  of any kind fixes it on top of the fit. The `??_GRuntimeClass` group is fixed only by moving the dead
  `??1TRuntime`/`??1RuntimeClass` nodes of SdSplashWave/SdSubCtl inside their objects. Those nodes are
  placed by the unsolved template-first order, so this was not applied (no source form; acceptance rule).
  The tool `icf4_*` named in the brief does not exist in `re/tools`.

**Functions.**

| function | result | what the original does |
|---|---|---|
| SdDetect::Action 0x100031c0 | **MATCH** (738 -> 746) | the top test is `if (!target) return;` with `sObject *obj = (sObject *)target;` after it, so cl does not thread the platform loop's first `obj` test (the re-test the sss pass saw). The ping is a local (`SoundSource *ping = m_pPing = Create(...)`, kept in edi). NaN-exact compares: `!(m_fDist > m_fRange)`, the sort condition `(!(m_fSpeed > 0) \|\| !(o->m_fSpeed <= 0)) && ((!(m_fSpeed > 0) && !(o->m_fSpeed <= 0)) \|\| !(m_fDist < o->m_fDist))`, `m_nCount <= 1` |
| SHSound::Message 0x100087b0 | **MATCH** (884 -> 892) | case 1 clears `m_pMusic`/`m_pBlur` inside the `if`. The 0x65..0x6E cases are in the source order 0x6C, 0x65, 0x6E, 0x6D, 0x66, 0x68, 0x69, 0x6A, 0x6B, 0x67 (cl emits case bodies in source order; the block order of the original gives it) |
| SonarCtl::Action 0x10009250 | DIFF (871 -> 880, original 868; same 0x370 padding) | **logic (NaN):** `if (vol < w) vol = w;`, `if (vol >= best)`. The heard volume is `(m_fDist - n) / (0.0f - n) * 27 + 70` with `n = m_fNear` (one load, `fchs`; a plain `-m_fNear` is folded into `70 - ...`; FITTED spelling). `inline RotateVector` (never inlined) gives `dir` in edi. Instruction diffs 139 -> 115. Residue +20: alignment of the remaining differences, accepted for the logic fixes |

Tried, not applied:
* SonarCtl::Action: the original computes the whole difference vector and then zeroes `v[1]`
  (`v[1] = o.t[1] - obj.t[1]` is stored and overwritten). This form gives 66 differing instructions, but 887
  bytes (padding 0x380, residue +1,959). The extra bytes come from m_fDot: ours keeps it in a stack temp
  (CSE across the `m_fDist = sqrt` block), while the original stores it with `fst` and reloads the member.
  No spelling found (assignment in the condition, a `dot` local, `FLD` stores, sum order). Apply it
  together with the m_fDot form. Registers left: the original caches 0 in ebx before the loop and keeps
  `l` in ebx inside it.
* Recipe 13: no DIFF function has the `imul / lea r,[t+sym]` (or `imul / add r,sym`) pattern.
* Recipe 32: only IsSubmerged 0x10006c80 shows it. The original keeps `z` and pops it after the hoisted
  `m11 * z`. `double z` with `float p[3] = { *x, *y, m11 * z }` and `p[2]` in the sum gives exactly that
  x87 sequence (35 -> 32 differing instructions). The frame then grows from 0xc to 0x18 (the original has
  0x10, with the product in the dead `obj` slot), and the residue rises by 1. Not applied. SonarCtl's extra
  `fstp st(0)` comes from the tail block layout, not from a double.
* GetState (12 short): every if/else-if/goto/empty-arm spelling compiles to the same code. The 12 bytes are
  the three early-out `je` that are near jumps in the original, because the merged `return 1` tail sits at
  the end there.
* SdAirplane Init (+1: the original copies the index with `mov eax, edx` before `cmp eax, 2`; casts, a
  local and an unsigned compare change nothing) and Action (-4: `top` cached in edi, obj/`&m_fVolume`
  ebp/ebx swapped): item-20 near misses, unchanged.
* SHSound::Action: still 6 short, with frame-slot and register differences all through it. The blur
  ramp stays unapplied.

## ss5 pass (2026-11-10): ten MATCHes, the Airplane GetClassID group

sh3match **172 -> 182** (MATCH_MIN), relink **45,866 -> 45,873** (RESIDUE_MAX re-bounded, see below). literal_scan 0
suspects, retscan 0 hits. No header was touched (only SdAirplane/SdAmbient/SdMusic/SdShipCtl/SdSubCtl.cpp, every line count
kept, the fitted spellings marked with trailing comments).

| function | result | what the original does |
|---|---|---|
| SdShipCtl::Init 0x10005890 | **MATCH** | **logic:** the Trace fallback for a nameless object is `"-"` (0x1000c014, in SdShipCtl's own string block after the format), not `""`. Found from the one reloc error: the original's `""` (0x1000bfbf) is BeforeRender's |
| SdShipCtl::Action 0x10005c90 | DIFF (20 bytes) | **logic (NaN):** the LOD switch-off test is `x*x + y*y + z*z >= m_fLodDistance * m_fLodDistance` (`test ah,41h / jp`), not `!(.. < ..)`: with a NaN distance the original keeps the full-detail sounds. Left: the `env` spill is stored before the two 1.0f pitch stores in the original (every order of the six statements, `a = b = 1.0f`, a 64-step ordinal sweep: no change) |
| SdShipCtl ctor 0x10005670 / copy ctor 0x10005720 | **MATCH** both | store order: the float constants before the zero line; `m_bLowDetail = other.m_bLowDetail` before the two zero stores (codegen-recipes item 40) |
| SdAirplane ctor 0x10001000 / copy ctor 0x10001090 | **MATCH** both | `for (int i = 0; i < 3; i++) m_pSound[i] = 0;` (as SdShipCtl writes it) puts the vptr store right after the base ctor (item 2's shape); the copy ctor also stores `m_bInit = false` last |
| SdSubCtl ctor 0x10006aa0 / copy ctor 0x10006b80 | **MATCH** both | `m_n74 = 5; for (i = 0; i < 5; i++) m_pInteriorSnd[i] = 0;` (the counted union array, see the sss pass) keeps the `5` store in place; copy ctor statement order from a greedy move search (item 40) |
| SdAmbientVol copy ctor 0x10002c60 | **MATCH** | `m_ppSources = 0;` before the two bools (permutation search) |
| SdAmbientVol::Action 0x10002e40 | **MATCH** | `char *id = m_pSounds[i].m_szIdentifier;` before the FindSoundSource call (the original computes the name pointer in eax before `mov eax, obj`) |
| SdMusic::Action 0x10004850 | **MATCH** | `m_pTracks != 0 && 0 < m_nTracks` (operand order FITTED; the original loads the count into ecx). Not ordinal-sensitive (64-step sweep at line 1) |

**Residue.** Per TU (each change alone on the ss4 tree): SdShipCtl +8 (the `"-"` literal alone +5: SdShipCtl's .rdata
block now has the original's internal layout but the whole .rdata sits 0x84 early, IAT and literal-order differences
before it), SdAirplane +1, SdSubCtl -2, SdAmbient/SdMusic 0. Every changed function now matches, so the bound is raised
to 45,873 (test comment).

**ICF audit: 2 wrong, but nothing flipped.** The `?GetClassID@AirplaneSoundClass` pair (original survivor 0x10001050,
right after the ctor) now shows as BAD. Our survivor did not change: the relinks before and after both have
`mov eax, 39D3571Bh; ret` at .text+0. The audit could not see it before. It anchors its window on matched
neighbours, and the two newly matching SdAirplane ctors gave it the anchors (135 -> 137). The keys (size, relocation count)
of every SdAirplane COMDAT are unchanged. Model checks (`build\tmp_ss5` scratch, removed):
* `icf3_search --single`: no single drop, move or add fixes the remaining groups.
* A move search over every node, live or dead, finds only coin flips. Moving `IsKindOf@SdAirplane` behind Action gives
  16/16 in the model, but the original has IsKindOf at 0x10001060, right after GetClassID, as ours does.
* The original's SdAirplane order is now known from the image: ctor, GetClassID, IsKindOf, copy ctor, GetRuntimeClass,
  Clamp, Clone, CreateInstance, `??_GSdAirplane` (0x10001190), Map, Message, Init, Action. Putting that order into the
  model gives 13-14/16. The other survivors are fitted to our present order (the FITTED nodes of the ss4 pass), so
  structural reorders break them.

**Destructor-emission rule (cl-emission-order.md, "A destructor compiled after its in-place callers").** It does not reach
the Controller group. Its members are the `??_G` of the `TRuntime<X>` bases and `??_GSdSplashWave`. No source function
deletes a `TRuntime<X>`: those `??_G` are referenced only by the template vftables, so they are template-instance IL at
the end of the TU. There is no in-place deleter and no `~X` cycle for the rule to act on. In SdMenu the original has
CreateInstance, `??_G TRuntime<SdMenu>` (the survivor, 0x10003910), `??_GSdMenu`, Clone and the copy ctor at the end, while ours has
`??_G TRuntime<SdMenu>` before the copy ctor and CreateInstance last. This is the open template-first order again. In the model, moving that
live node in front of SdMenu::Action (#117>109) gains one group (15/16), but the original has the node near the end of
the object. So that move is a coin flip and was not pursued as source.

**SdAirplane under a scratch PCH** (`StdAfx.h` = SdCommon.h, `ss_exp.py --pch`): `??_GSdAirplane` moves behind
Clone, next to the original's Clone, CreateInstance, `??_G`. Map, Message, Init and Action still come before them. In the
original those four must be end-phase functions too, but no in-TU callee explains that. With the 15th Rich-header object
(Placeholder.obj) linked last, this keeps the PCH or split-object question open. Not applied (the cbp pass verdict stands).

Tried, not applied:
* SdAirplane::Init `mov eax, edx; cmp eax, 2`: 14 compare spellings (`(short)`, `(unsigned char)`, `n - names`, `i != 1`,
  nested ifs, float, unsigned range): none copies the index first.
* SdSubCtl::Init: the original pushes `1, 4, ""` before it stores the previous CreateSoundSource result and loads
  `m_pOwner`/`m_pInside`. Not attempted beyond reading it.
* SdAmbient::Action: the register rotation starts at the `m_Snd.m_pSound[g_nAmbientEnv]->Message(1, 1, 1)` vptr load
  (original edx, ours eax). `inline`/`noinline inline` SetVolume changes nothing. A local copy of the sound gives 55 -> 52
  differing instructions, not applied.
