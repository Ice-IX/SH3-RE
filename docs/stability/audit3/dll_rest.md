# Audit 3: the remaining DLLs and plugins, reconstruction against the original binaries

Read-only audit of the DIFF functions (compiled bytes differ from `vanilla/steam/<image>`) of
EffectManagers.act, Multiplayer.act, SH3Sound.act, CameraBehavior.act, StateMachineCtl.act, CameraManager.act,
EventCamera.act, anim.act, BezierWaypoint.act, FileManager.dll, MessageNet.dll, Utils.dll, MissionEngine.dll,
Particles.act, LipsSync.act and movietex.act. Question per function: codegen-only, or a behaviour difference
from the original (a reconstruction bug). Subject is the source as of tag `v1.3`, without the `*_CP` hooks and
without stage-2 (`STAB_*`) code; line numbers are `v1.3` line numbers.

## Result

* **100 DIFF functions, 100 checked.** 92 were read side by side, hunk by hunk (aligned listing of our object
  code against the original's bytes). The 8 Particles functions were not read in full: their hunks were
  scanned for call, constant, compare and branch differences (none), and their x87 evaluation order rests on
  the emulation (P4's runs at 24- and 53-bit, this audit's at 64-bit). All 100 went through the automated
  checks under Method.

  | image | DIFF | codegen-only | same code (report artefact) | behaviour difference |
  |---|---|---|---|---|
  | EffectManagers.act | 17 | 16 | 1 | 0 |
  | Multiplayer.act | 15 | 15 | 0 | 0 |
  | SH3Sound.act | 10 | 9 | 0 | 1 (precision, A3-DLL-01) |
  | CameraBehavior.act | 7 | 7 | 0 | 0 |
  | StateMachineCtl.act | 7 | 3 | 4 | 0 |
  | CameraManager.act | 4 | 3 | 1 | 0 |
  | EventCamera.act | 4 | 4 | 0 | 0 |
  | anim.act | 2 | 2 | 0 | 0 |
  | BezierWaypoint.act | 2 | 2 | 0 | 0 |
  | FileManager.dll | 2 | 2 | 0 | 0 |
  | MessageNet.dll | 2 | 2 | 0 | 0 |
  | Utils.dll | 15 | 10 | 5 | 0 |
  | MissionEngine.dll | 1 | 1 | 0 | 0 |
  | Particles.act | 8 | 7 | 0 | 1 (precision, known, A3-DLL-02) |
  | LipsSync.act | 3 | 2 (one latent, A3-DLL-03) | 1 | 0 |
  | movietex.act | 1 | 1 | 0 | 0 |
  | StateMachine.dll, property.dll, Intro.dll, DrawLib.dll | 0 | | | every function is MATCH |

* **No logic difference found**: no wrong constant, call, call order, branch polarity, signedness or field
  offset in any of the 100 functions.
* **2 x87 precision differences**: A3-DLL-01 (new, `SonarCtl::Action`) and A3-DLL-02 (the documented P4
  exception in `ParticleGenerator::BeforeRender`). Neither is perceptible.
* **1 latent difference** (A3-DLL-03, `LipsSync::Action`): equal as long as `LipsSync::Play` does not touch
  the phrase queue, which it does not.
* **1 finding about the earlier evidence** (A3-DLL-04): the package documents call 24-bit "the game's" x87
  precision and accept "53-bit-only" differences on that ground, but sh3.exe sets 64-bit precision at the start
  of every frame. For the images of this audit the gap is closed here: the packages' evidence harnesses were
  re-run at 64-bit (Method 5), and only A3-DLL-02 differs. The accepted SH3Collisions / EnvSim exceptions rest
  on the same assumption and are outside this audit.
* Sound.act (50 DIFF) is not on this audit's list; see `dll_kernel_envsim_sound.md`.

## Method

1. **Our side**: the objects of `build\eos_final\<image>\obj\` (2026-11-25, the build_all_dlls.py output of the
   end of stage 1). Between that build and `v1.3` the sources of these 16 images changed only in the `CP*`
   files and in IniFile.cpp (`NewSection`), UserPath.cpp, SdSpeechCtl.cpp and CameraEffects.cpp, none of it in a
   DIFF function (`git diff 7042fa4 v1.3`). 98 of the 100 function
   sizes equal the sizes in `re/progress`; the two others are a report misbinding (Utils 0x10001ac0) and
   `LipsSync::Action`, which is 8 bytes shorter in the DLL build than in the report's compile.
2. **Aligned listings** (capstone; scripts in the scratch directory, not in the repo): our function from the
   COFF object with its relocations by symbol name, the original from the image, the two instruction lists
   aligned with difflib after masking relocated operands and `[esp+K]` displacements. Per function the tool
   also checks the branch targets of aligned jumps; import names, string literals and float constants behind
   aligned relocations (by content); switch jump tables and byte index tables (8 tables in 5 functions, all
   equal); stack-slot use (a def-use scan; its hits were read: slot permutations and commuted `fmul` operands).
3. **Multisets per function**, both sides: call targets by name, float constants by value, integer immediates
   above 16, the x87 instruction mix by operand width and place (stack slot / member), and the ordered call
   sequence. Result: every call sequence is in the same order, apart from the misbound report pairs and three
   layout effects (a tail-merged call site in `FastParticleGenerator::BeforeRender`, a rotated loop in
   `CInteriorSMProxy::Action`, a tail call in `CPageNetSession::PollJoining`); no immediate differs; float constants
   differ in two places (`SMActionInst::WaitUntilElapsed`: the 0 is a double in ours, a float in the original;
   `EvLaunchBomb::Action`: the original multiplies by a 1.0f constant).
4. **Data symbols across all functions** of these images, MATCH ones included: each named static or global
   maps to one original address in every function that uses it. The only names with two addresses are
   same-named statics of different translation units, compiler-generated `$E` thunks, and `g_nGSSessionHead` /
   `g_nGSSessionPlayers`, swapped inside one commutative sum (GSRegistry.cpp:234, 0xe1 + 0x108).
5. **Emulation at 64-bit x87 precision**: the evidence harnesses of the packages (re/archive/experiments/p1, p2, p3,
   p4: emucheck.py runs the original's and our function in unicorn and compares written memory, reads and call
   arguments) were re-run with control word 0x037f on copies of the `eos_final` DLLs in the scratch directory.
   The packages had run them at 0x027f (53-bit) and 0x007f (24-bit) only. No game, build or toolchain was run.

| harness set, x87 control word 0x037f | functions | result |
|---|---|---|
| p4 runs.sh: fpg_update, fpg_message, fpg_br, fpg_br_args, pg_ubp, pg_uop, pg_act, fpg_act, pg_br_53 | the 8 Particles DIFF functions | all PASS, 2,600 cases |
| p4 pg_br with full spin (the input set of `pg_br_24`) | `ParticleGenerator::BeforeRender` | **61 of 300 cases differ** (A3-DLL-02) |
| p3 gen_seg / gen_tri / gen_bb / gen_sph / gen_mesh and generic inputs, with `--fpx` | Utils `GetDistance` x2, `IntersectBBwithBB`, `IntersectSphereWithBB`, `IntersectSphereMesh` | all PASS, 3,000 cases |
| p2 cb_freemove, cb_onexpl, cb_small, cb_axismsg, cb_followpath | the 7 CameraBehavior DIFF functions | all PASS, 1,096 cases |
| p2 snd_* | SH3Sound `SonarCtl::Action`, `IsSubmerged`, `SdAirplane::Init`, `SdAirplane::Action`, `SdShipCtl::Action`, `SdSubCtl::Action`, `SdSubCtl::Init`, `SHSound::Action`, `SdAmbient::Action`, `SdMusic::GetState` | all PASS, 1,934 cases |
| p2 wait_cases | StateMachineCtl `SMActionInst::WaitUntilElapsed` | PASS, 180 cases |
| p1 runs.sh missionengine, eventcamera, lipssync, anim | `GetInGameTime`, the 4 EventCamera, 2 LipsSync and 2 anim DIFF functions | all PASS, 4,563 cases |

Not re-run at 64-bit: EffectManagers, Multiplayer, CameraManager, FileManager, MessageNet, BezierWaypoint, movietex,
the Utils functions outside Geometry.cpp, the other StateMachineCtl functions. Their DIFF functions have the
same x87 instruction mix on both sides (Method 3) or no x87 code at all.

What the emulation does not prove: the inputs are the packages' own. A difference that needs an input they do
not generate (A3-DLL-01 is one) is found only by reading.

## Findings

### A3-DLL-01: SonarCtl::Action compares the rounded m_fDot, the original the unrounded value

* Image / function: SH3Sound.act, `SonarCtl::Action` 0x10009250 (0x100094a7-0x100094c0).
* File: `src/SH3Sound/SonarCtl.cpp:190-191`.
* Original:

  ```
  100094a7: faddp st(1)                    ; dot = v.x*dir.x + v.y*dir.y + v.z*dir.z, on the x87 stack
  100094a9: fcom  dword ptr [0x1000b36c]   ; dot > 0.0f ?   unrounded
  100094af: fst   dword ptr [esi+0x6c]     ; m_fDot = (float)dot; dot stays on the stack
  100094b9: fcomp st(1)                    ; dot > limit ?  unrounded
  100094db: fld   dword ptr [esi+0x6c]     ; the volume formula uses the float m_fDot
  ```
* Ours (build `eos_final`, SonarCtl.obj):

  ```
  faddp st(1)
  fstp  dword ptr [esp+0x18]               ; rounded to float first
  fld   dword ptr [esp+0x18]
  fcomp dword ptr [__real@00000000]        ; m_fDot > 0.0f   rounded
  mov   dword ptr [esi+0x6c], ecx
  fld   dword ptr [esp+0x18]
  fcomp st(1)                              ; m_fDot > limit  rounded
  ```
  Source: `m_fDot = v[0] * m_vDir[0] + v[1] * m_vDir[1] + v[2] * m_vDir[2];`
  `if (m_fDot > 0.0f && m_fDot > limit) {`
* Effect: at 53- or 64-bit precision, a hydrophone contact whose dot product lies within the float rounding
  of the beam limit (`limit` = `m_fCos`, a stored float, beyond 100 units) can be "in the beam" in the original
  and outside it in ours for that frame, or the reverse. That is one contact exactly on the beam edge, on the
  order of 1 in 2^24 per contact and frame there. `m_bHeard` and the contact's volume for that frame are what
  change. Equal at 24-bit precision. Everything after the test (`m_fDot`, the volume formula) is the same.
* Not hit by the P2 harness (snd_sonar, 61 worlds: equal at 24-, 53- and 64-bit).
* Confidence: high for the code difference (both listings read); the effect is negligible.

### A3-DLL-02: ParticleGenerator::BeforeRender, rotated LOOKATCAMERA quads (known P4 exception, live in the game)

* Image / function: Particles.act, `ParticleGenerator::BeforeRender` 0x10008f40.
* File: `src/Particles/ParticleGenerator.cpp:1023` (the LOOKATCAMERA corners through the inline `TransformW`,
  line 1018).
* Original against ours: the original keeps corner products on the x87 stack where ours spills them to float.
  x87 mix of the function, ours / original: `fmul [stack slot]` 15 / 27, `fstp [member]` 37 / 48, `faddp`
  30 / 42, `fadd st` 16 / 8. docs/dll-rebuild/P4.md:82-87 documents it: "at 53-bit precision only ... Exact at
  the game's 24-bit precision".
* Measured here at 64-bit, the precision sh3.exe sets (A3-DLL-04): 61 of 300 harness cases differ in a
  camera-space vertex passed to `sCamera::DrawPrimitive`; 53 of them by less than 1e-6 relative, 8 by more
  (largest seen: 0xbc2585f7 against 0xbc258661, a cancelling sum near -0.0101; the absolute error is still
  below one ulp of the summands). With spin below 1e-4 (`pg_br_53`) 0 of 300 differ.
* Effect: render only, sub-pixel; no game state. Confidence: high (measured).

### A3-DLL-03 (latent): LipsSync::Action reads the queue head after Play(), the original before

* Image / function: LipsSync.act, `LipsSync::Action` 0x100033fe (0x100035f0-0x1000360f).
* File: `src/LipsSync/LipsSync.cpp:276-277`.
* Original:

  ```
  100035f0: mov  eax, [esi+0x48]
  100035f3: mov  edi, [eax]            ; the first queue node, read before Play
  100035fa: call [c_str]
  10003603: call [ebx+0x38]            ; Play
  10003606: push edi                   ; erase the node read above
  1000360f: call list<string>::erase
  ```
* Ours: `Play((char *)m_Queue.front().c_str());` `m_Queue.pop_front();`, which compiles to Play, then
  `mov eax, [ecx+4]; push dword ptr [eax]; call list<string>::erase`: it erases whatever is first after Play.
* Effect: none in the shipped code. `LipsSync::Play` (LipsSync.cpp:49) does not touch `m_Queue`. If Play, or
  `CSpeechCtl::Speak` under it, ever queued or cleared phrases, ours would erase another node than the original.
* Confidence: high for the code; no behaviour difference today.

### A3-DLL-04: "the game's 24-bit precision" in the package documents is not what the game runs

* Evidence: `src/SH3/Main.cpp:153`, first statement of `DoFrame`: `_controlfp(_PC_64, _MCW_PC);`. In the
  original: sh3.exe 0x00401c59 `push 0x30000; push 0; call [_controlfp]` (function 0x00401c10, MATCH). The
  device is created without `D3DCREATE_FPU_PRESERVE` (Kernel OTLENG_dx.CPP:422), so Direct3D lowers the
  precision to 24 bit at CreateDevice / Reset, and DoFrame raises it to 64 bit at the start of the next frame.
  The controllers' `Action` code and the render pass of a frame therefore run at 64-bit precision.
  docs/dll-rebuild/K3.md:37 says so and tested 0x037f for Kernel; the plugin packages did not.
* Documents that state the opposite: docs/dll-rebuild/DLL_OVERVIEW.md:220 ("53-bit-only 1-ulp differences that
  are exact at the game's 24-bit precision": SH3Collisions Constrain, Push, CTerrainCollider::Collide,
  SweptSphere, ImpulseBetween, ImpulseOnSurface, CollidePair, RayCollide; EnvSim RandomWeather), P4.md:48 and
  :85, K4.md:39, P11.md:190, EOS1_eosB.md:81 and :196.
* Consequences:
  1. An accepted exception that is "53-bit only" is live in the game. In this audit's images that is A3-DLL-02
     (render only). The SH3Collisions list above is collision response, game state; it belongs to that image's
     audit and should be read with 64-bit in mind.
  2. A fix that reproduces "kept on the x87 stack" with a `double` temporary is exact at 53-bit and not
     necessarily at 64-bit. For the images here the 64-bit re-run (Method 5) shows no such case.
* Confidence: high for the facts. How much consequence 1 matters outside these 16 images was not measured here.

## Smaller observations (no behaviour difference)

* `SdAirplane::Init` (SdAirplane.cpp:85): `(char)n->index != 2` where the original compares the whole int
  (`mov eax, edx; cmp eax, 2` at 0x1000137a). The table holds 0, 1, 2. The source comment calls it an
  approximation.
* `EvLaunchBomb::Action` 0x100031e0: the original has `fmul dword ptr [0x100043f8]` (1.0f) on the weapon range
  at 0x1000330f before squaring it; ours has no such multiplication. Same value.
* `FastParticleGenerator::Update` 0x10003930: the original still executes a `strcmp(b->m_Name, "btf")` whose
  result nothing uses (0x10003af9); ours does not read the name. Known (P4).
* `CReplayWriter::Open` 0x1000bb20: ours tests `m_Stream.error` on the append path too; the stream was
  initialised a few instructions earlier and nothing ran in between, so it is 0.
* `CFileMessage::Serialize`, `SdAirplane::Action`, `SonarCtl::Action`: our code keeps ecx / edx alive across a
  call to a function of the same translation unit (cl 13.10 uses the callee's register use); the original
  reloads. Correct as compiled; it holds only while the callee stays in that translation unit.
* Report artefacts: 0x10001a20 (EffectManagers), 0x10001290 (StateMachineCtl), 0x10002566 (LipsSync) and
  0x10001ac0 (Utils) are `logic_error::what`, which the report paired with `_Node::~_Node`; CameraManager
  0x10001f40 and 0x10001f90 and Utils 0x10002f30 carry the wrong symbol in the report (they are a `??_G` or a
  destructor). In each case our function of the right name was compared.

## Every DIFF function

Verdicts: **codegen** = the same operations with other registers, stack slots, block order or instruction
scheduling; **identical code** = no instruction differs (the report's DIFF comes from a data address or a
pairing); **report misbinding** = the report compared the wrong pair, the right pair is equal; **BEHAVIOUR** =
a finding above. Size and similarity are the report's (`re/progress`).

| image | address | function | file:line | size | similarity | verdict | difference |
|---|---|---|---|---|---|---|---|
| effectmanagers | 0x10001070 | `TransformPoint` | EffectLauncher.cpp:71 | 94 | 0.894 | codegen | the three components are computed in another order (x,y,z / x,z,y); all loads precede the stores |
| effectmanagers | 0x100012f0 | `EffectLauncher::Action` | EffectLauncher.cpp:93 | 256 | 0.883 | codegen | scratch registers / argument push scheduling; same arguments to TransformPoint, VectorInverseRotate, GetColumn, GetMatrix |
| effectmanagers | 0x10001420 | `EffectLauncherClass::CreateInstance` | EffectLauncher.cpp:146 | 94 | 0.574 | codegen | vftable and two float member stores scheduled later |
| effectmanagers | 0x10003730 | `PlayRandomEffectsAction::Execute` | InteriorActions.cpp:47 | 135 | 0.252 | codegen | early-exit block placement, one more saved register |
| effectmanagers | 0x10001b70 | `InteriorEffectsManager::PlayEffect` | InteriorEffectsManager.cpp:143 | 382 | 0.275 | codegen | redundant reloads of a stack slot, loop alignment |
| effectmanagers | 0x100029a0 | `~InteriorEffectsManager` | InteriorEffectsManager.cpp:269 | 180 | 0.178 | codegen | registers; the original stores the CTimers vftable inline before the same ~CTimers call |
| effectmanagers | 0x10003410 | `InteriorEffectsManager::ctor` | InteriorEffectsManager.cpp:284 | 266 | 0.951 | codegen | vftable store scheduled earlier |
| effectmanagers | 0x10003540 | `InteriorEffectsManager::ctor(copy)` | InteriorEffectsManager.cpp:296 | 270 | 0.93 | codegen | vftable store / one load scheduled differently |
| effectmanagers | 0x10001a20 | `_Tree_nod::_Node::~_Node (report symbol)` | InteriorEffectsManager.cpp:324 | 9 | 1.0 | report misbinding | the annotation is logic_error::what; the report bound it to ~_Node (same shape). Ours what() = the original bytes |
| effectmanagers | 0x10003a90 | `CInteriorSMProxy::Action` | InteriorSMProxy.cpp:39 | 376 | 0.543 | codegen | registers, loop rotation of the parent walk (one duplicated IsKindOf call site) |
| effectmanagers | 0x10003c50 | `HullIntegrity::Execute` | InteriorSMProxy.cpp:108 | 97 | 0.856 | codegen | tail block order (fstp before / after the shared return) |
| effectmanagers | 0x10003cd0 | `HasFloodIn::Execute` | InteriorSMProxy.cpp:133 | 92 | 0.467 | codegen | al / cl for the first character of the inline strcmp |
| effectmanagers | 0x10003d30 | `HasDamageOn::Execute` | InteriorSMProxy.cpp:146 | 92 | 0.467 | codegen | al / cl for the first character of the inline strcmp |
| effectmanagers | 0x10003db0 | `NoFloodIn::Execute` | InteriorSMProxy.cpp:167 | 97 | 0.907 | codegen | al / cl for the first character of the inline strcmp |
| effectmanagers | 0x10003e70 | `PlayLightEffect::Execute` | InteriorSMProxy.cpp:212 | 114 | 0.982 | codegen | scratch register |
| effectmanagers | 0x10004480 | `CLightEffect::ctor(copy)` | LightEffect.cpp:100 | 191 | 0.34 | codegen | block order of the empty-list arm |
| effectmanagers | 0x10004e20 | `TRuntime<CTextureChanger>::RuntimeClass::CreateInstance` | TextureChanger.cpp:71 | 82 | 0.976 | codegen | one member store scheduled one instruction later |
| multiplayer | 0x100036c0 | `CMPStream::WriteString` | FileTransfer.cpp:262 | 90 | 0.656 | codegen | block order of the overflow exit, scratch register |
| multiplayer | 0x10003f50 | `CFileMessage::Serialize` | FileTransfer.cpp:363 | 432 | 0.521 | codegen | operand registers of the m_n30 / m_n2C compare; ours omits `mov ecx, esi` before SerializeShort because cl knows the same-TU SerializeByte keeps ecx |
| multiplayer | 0x10007a60 | `CLobby::Init` | Lobby.cpp:251 | 286 | 0.986 | codegen | eax / edx swapped |
| multiplayer | 0x10005460 | `CLobbyRemote::Download` | LobbyRemote.cpp:179 | 353 | 0.796 | codegen | this in edi / ebp, epilogue order |
| multiplayer | 0x10006510 | `CLobbyRemote::ctor` | LobbyRemote.cpp:514 | 597 | 0.978 | codegen | order of the two vftable stores |
| multiplayer | 0x1000c900 | `CPageNetSession::PollJoining` | PageNetSession.cpp:180 | 458 | 0.092 | codegen | registers; `cmp ax, imm16` against `movsx` + `cmp eax, imm32`; a tail call of vf60 |
| multiplayer | 0x1000d8f0 | `CPageNetSession::PollConnecting` | PageNetSession.cpp:547 | 605 | 0.983 | codegen | `mov ecx, 9` scheduled two instructions earlier |
| multiplayer | 0x1000c2a0 | `CPageBase::StartGame` | Pages.cpp:119 | 590 | 0.183 | codegen | frame slots, format-string selection by cmov-style moves against two pushes |
| multiplayer | 0x1000bb20 | `CReplayWriter::Open` | Replay.cpp:797 | 247 | 0.559 | codegen | the "ab" arm out of line; ours re-tests m_Stream.error on the append path, where it is still 0 |
| multiplayer | 0x1000bc20 | `CReplayWriter::SendNetChunk` | Replay.cpp:821 | 234 | 0.974 | codegen | scratch registers of the fwrite arguments (same arguments) |
| multiplayer | 0x10035780 | `CGameClient::Send` | GameClient.cpp:61 | 122 | 0.992 | codegen | `cmp eax, edi` / `cmp edi, eax` before sete |
| multiplayer | 0x1003ba80 | `CGameServer::ReadPlayers` | GameServer.cpp:408 | 167 | 0.964 | codegen | scratch registers of the three log arms (same strings per case) |
| multiplayer | 0x1003e920 | `CGSAddress::GetLocalIp` | GSAddress.cpp:154 | 98 | 0.449 | codegen | the original tests the address of a local for null (never null) |
| multiplayer | 0x100448a0 | `CGSLinkService::Dispatch` | GSLink.cpp:189 | 173 | 0.965 | codegen | prologue order; the callee name differs only by an identical-code fold |
| multiplayer | 0x100103b0 | `GSParseSection` | GSIniFile.cpp:29 | 91 | 0.077 | codegen | index against pointer arithmetic in the copy loop; same bytes written |
| sh3sound | 0x10001280 | `SdAirplane::Init` | SdAirplane.cpp:76 | 337 | 0.792 | codegen (narrowing, no effect) | source compares `(char)n->index != 2`, the original the whole int; the table holds 0, 1, 2 |
| sh3sound | 0x100013e0 | `SdAirplane::Action` | SdAirplane.cpp:98 | 746 | 0.261 | codegen | ours keeps edx / ecx across the same-TU Map call (cl knows Map leaves them), the original reloads |
| sh3sound | 0x10002330 | `SdAmbient::Action` | SdAmbient.cpp:197 | 1679 | 0.956 | codegen | scratch registers of the two SetVolume calls (same order, same arguments) |
| sh3sound | 0x10003ec0 | `SdMusic::GetState` | SdMusic.cpp:295 | 324 | 0.08 | codegen | block placement of the shared return |
| sh3sound | 0x10005c90 | `SdShipCtl::Action` | SdShipCtl.cpp:143 | 1486 | 0.987 | codegen | one store scheduled two instructions later |
| sh3sound | 0x10006c80 | `IsSubmerged` | SdSubCtl.cpp:79 | 244 | 0.68 | codegen | loop-invariant product hoisted in both, other registers / slots |
| sh3sound | 0x10006fe0 | `SdSubCtl::Init` | SdSubCtl.cpp:149 | 1143 | 0.939 | codegen | store / load scheduling of independent members |
| sh3sound | 0x10007460 | `SdSubCtl::Action` | SdSubCtl.cpp:201 | 1861 | 0.419 | codegen | registers, jump threading of two repeated null tests |
| sh3sound | 0x10008170 | `SHSound::Action` | SHSound.cpp:188 | 1591 | 0.507 | codegen | registers, the original re-tests a pointer already tested, bl against a stack byte for the music flag |
| sh3sound | 0x10009250 | `SonarCtl::Action` | SonarCtl.cpp:138 | 880 | 0.165 | BEHAVIOUR (x87 precision, A3-DLL-01) | m_fDot is rounded to float before the two beam compares; the original compares the unrounded x87 value |
| camerabehavior | 0x10001730 | `CAxisRotation::Message` | AxisRotation.cpp:47 | 388 | 0.443 | codegen | eax / edx for the sInput pointer; switch tables identical |
| camerabehavior | 0x10005880 | `CFollowPath::Initialize` | FollowPath.cpp:110 | 503 | 0.974 | codegen | lea against mov+add, a vftable load scheduled later |
| camerabehavior | 0x100072b0 | `CFreeMove::Action` | FreeMove.cpp:165 | 1121 | 0.505 | codegen | `fld m; fmul st(1)` against `fmul m` (same operands, same rounding) |
| camerabehavior | 0x10009150 | `CRestrictedRotation::Init` | RestrictedRotation.cpp:69 | 114 | 0.921 | codegen | one fld scheduled one instruction later |
| camerabehavior | 0x1000a030 | `CMechShocksPendulum::OnExplosion` | ShocksCollision.cpp:254 | 252 | 0.786 | codegen | `fld m; fmul st(1)` against `fmul m` |
| camerabehavior | 0x1000aa90 | `CSpring::Action` | Springs.cpp:116 | 349 | 0.994 | codegen | commutative fadd operand order |
| camerabehavior | 0x1000aeb0 | `CRuntimeRotSpring::CreateInstance` | Springs.cpp:193 | 105 | 0.752 | codegen | two float member stores scheduled later |
| statemachinectl | 0x100010a0 | `CFakeAction::Execute` | FakeActionCtl.cpp:122 | 245 | 0.669 | codegen | strcmp result as sete against two return blocks |
| statemachinectl | 0x10001290 | `_Tree_nod::_Node::~_Node (report symbol)` | FakeActionCtl.cpp:192 | 9 | 1.0 | report misbinding | logic_error::what, as in EffectManagers |
| statemachinectl | 0x100050b0 | `FindInHierarchy` | ObjFind.cpp:10 | 80 | 1.0 | identical code | 0 instruction differences (pairing artefact of the report) |
| statemachinectl | 0x100033e0 | `SMActionInst::WaitUntilElapsed` | SMActionInst.cpp:311 | 133 | 0.992 | codegen | the constant 0 is loaded as a double in ours, as a float in the original |
| statemachinectl | 0x10002360 | `SayNumber` | StateMachineCtl.cpp:48 | 252 | 0.845 | codegen | esi / edi swapped, one lea scheduled earlier |
| statemachinectl | 0x10003ee0 | `StateMachineWrapper::GetRuntimeClass` | StateMachineWrapper.cpp:162 | 6 | 1.0 | identical code | returns the address of its class object; only the static's address in the report differed |
| statemachinectl | 0x10004010 | `StateMachineClassInst::GetRuntimeClass` | StateMachineWrapper.cpp:190 | 6 | 1.0 | identical code | as 10003ee0 |
| cameramanager | 0x10001f40 | `~CRuntimeCamUserData (report symbol)` | GameCameras.cpp:64 | 12 | 0.667 | codegen | (report symbol wrong: this is CRuntimeCamUserData ??_G) ours stores the vftable before ~CRuntimeProps: a dead store |
| cameramanager | 0x10001f90 | `operator delete (report symbol)` | GameCameras.cpp:68 | 6 | 0.667 | codegen | (report symbol wrong: this is ~CCamUserData) the original keeps it out of line, ours inlines it into the configurator's destructor |
| cameramanager | 0x10002510 | `TConfiguratorCtl<CCamUserData>::~ (report symbol)` | GameCameras.cpp:110 | 67 | 0.388 | codegen | same destructor sequence (~CCamUserData, IConfigurator vftable, ~sController), inlined differently |
| cameramanager | 0x10002610 | `TRuntime<TConfiguratorCtl>::??_G` | GameCameras.cpp:116 | 32 | 1.0 | identical code | 0 instruction differences |
| eventcamera | 0x10002470 | `CEventCamera::ctor` | EventCamera.cpp:186 | 1497 | 0.967 | codegen | scratch registers, one load scheduled earlier |
| eventcamera | 0x10001f50 | `CEventCamera::Message` | EventCamera.cpp:433 | 1214 | 0.587 | codegen | registers, the m_bEventsOff store scheduling, block order of the two torpedo-distance tests; switch tables identical |
| eventcamera | 0x10002dc0 | `EvLaunchTorpedo::Action` | EvLaunch.cpp:160 | 425 | 0.311 | codegen | eax / ecx for one pointer |
| eventcamera | 0x100031e0 | `EvLaunchBomb::Action` | EvLaunch.cpp:276 | 521 | 0.614 | codegen (no value change) | the original multiplies the range by a 1.0f constant, ours does not; edi / ebp swapped |
| anim | 0x10001760 | `AnimationControl::Play` | Anim.cpp:54 | 1544 | 0.62 | codegen | registers, `jge` / `jns` after `test al, al`, load-add-store against `add byte [m]`; switch table identical |
| anim | 0x10001470 | `AnimationControl::Overlaps` | Anim.cpp:337 | 239 | 0.983 | codegen | one mov scheduled one instruction later |
| bezierwaypoint | 0x10001bd0 | `BezierWP::ctor` | BezierWaypoint.cpp:50 | 189 | 0.751 | codegen | push scheduling of the EngAlloc arguments |
| bezierwaypoint | 0x100017a0 | `BezierWP::Load` | BezierWaypoint.cpp:290 | 163 | 0.742 | codegen | scratch registers, the constant 1 through a register |
| filemanager | 0x10002390 | `CBigFileManager::OpenBigFile` | BigFile.cpp:278 | 749 | 0.909 | codegen | esi / edi swapped for the file name / size, scratch registers |
| filemanager | 0x10005dc0 | `CIniFile::CreateIniData` | IniFile.cpp:697 | 710 | 0.307 | codegen | zero register ebx / edi, -1 through a register, the '=' store as an immediate |
| messagenet | 0x100036a0 | `MsgNet::CMessenger::BeginBuffers` | Message.cpp:463 | 154 | 0.084 | codegen | registers (index in bl / cl, this in edi / ebp); same machine-number formula |
| messagenet | 0x100045a0 | `MsgNet::CMessenger::Update` | Message.cpp:694 | 1264 | 0.691 | codegen | the list iterator spilled in ours and kept in edi in the original |
| utils | 0x10001090 | `CDatRead::ReadString` | DatStream.cpp:74 | 107 | 0.907 | codegen | registers of the two hoisted members (commutative add) |
| utils | 0x10001990 | `GameplaySettings::Init` | GameplaySettings.cpp:170 | 191 | 0.455 | codegen | zero in ebx / eax, a string push scheduled before the member stores |
| utils | 0x10004150 | `utl::GetDistance` | Geometry.cpp:153 | 308 | 0.916 | codegen | commutative operand order of two products |
| utils | 0x10004290 | `utl::GetDistance` | Geometry.cpp:184 | 1464 | 0.663 | codegen | stack slots, the |dist| copy; switch table identical |
| utils | 0x10004850 | `utl::IntersectBBwithBB` | Geometry.cpp:321 | 2165 | 0.885 | codegen | 586 instructions in the same order; only stack slots (arrays laid out in another order) and commutative fmul operands |
| utils | 0x100050d0 | `utl::IntersectSphereWithBB` | Geometry.cpp:508 | 197 | 0.716 | codegen | the original reloads out[2] from memory, ours keeps the same float on the x87 stack (a loaded float, no rounding) |
| utils | 0x100051a0 | `utl::IntersectSphereMesh` | Geometry.cpp:525 | 403 | 0.985 | codegen | scratch registers; the unnamed statics s_x / s_y / s_z |
| utils | 0x10001ac0 | `std::logic_error::what` | InitManager.cpp:135 | 14 | 0.143 | identical code | pairing artefact (logic_error::what) |
| utils | 0x10002d20 | `GetLanguage` | Language.cpp:73 | 36 | 1.0 | identical code | only the unnamed statics' addresses in the report |
| utils | 0x10002d50 | `SetLanguage` | Language.cpp:89 | 328 | 0.957 | codegen | the s_nLanguage1 store scheduled before the FindByID argument pushes |
| utils | 0x10002ea0 | `GetVoiceShortPath` | Language.cpp:123 | 6 | 1.0 | identical code | returns the address of s_szVoicePath |
| utils | 0x10002f30 | `~CLocalVars (report symbol)` | Language.cpp:173 | 29 | 0.897 | codegen | (report symbol wrong: this is CLocalVars ??_G) the original inlines the destructor, ours calls ??1 |
| utils | 0x10003000 | `ReportDlgProc` | MiniDumper.cpp:47 | 710 | 1.0 | identical code | only literal / static addresses |
| utils | 0x100032d0 | `TopLevelFilter` | MiniDumper.cpp:104 | 1366 | 0.62 | codegen | scratch registers, local buffer layout |
| utils | 0x10003830 | `InitMiniDumper` | MiniDumper.cpp:268 | 99 | 1.0 | identical code | only the static's address |
| missionengine | 0x10001320 | `CMissionEngine::GetInGameTime` | MissionEngine.cpp:150 | 309 | 0.592 | codegen | ebp / edi swapped, the order in which two integer terms are converted |
| particles | 0x10003930 | `FastParticleGenerator::Update` | FastParticleGenerator.cpp:494 | 1355 | 0.119 | codegen (dead code dropped) | the original keeps a strcmp(b->m_Name, "btf") whose result nothing uses; ours has no such read. Spill pattern differs; equal in emulation at 64-bit precision |
| particles | 0x10003eb0 | `FastParticleGenerator::Action` | FastParticleGenerator.cpp:613 | 1876 | 0.841 | codegen | x87 stack order (fxch / fmulp) |
| particles | 0x10002120 | `FastParticleGenerator::BeforeRender` | FastParticleGenerator.cpp:848 | 3764 | 0.177 | codegen | the first SetDrawListRange call merged into the third's block; registers / slots |
| particles | 0x100033d0 | `FastParticleGenerator::Message` | FastParticleGenerator.cpp:1178 | 632 | 0.334 | codegen | loop entry tests, registers |
| particles | 0x10008960 | `ParticleGenerator::Action` | ParticleGenerator.cpp:401 | 1463 | 0.528 | codegen | one fxch |
| particles | 0x10006cb0 | `UpdateBitmapParticle` | ParticleGenerator.cpp:615 | 3248 | 0.169 | codegen | x87 spill slots / order; equal in emulation at 24-, 53- and 64-bit precision |
| particles | 0x100079a0 | `UpdateObjectParticle` | ParticleGenerator.cpp:835 | 1495 | 0.155 | codegen | x87 spill slots / order; equal in emulation at 24-, 53- and 64-bit precision |
| particles | 0x10008f40 | `ParticleGenerator::BeforeRender` | ParticleGenerator.cpp:1023 | 2536 | 0.32 | BEHAVIOUR (x87 precision, A3-DLL-02) | rotated LOOKATCAMERA quads: camera-space vertices differ in the last bits at 53- and 64-bit precision (render only) |
| lipssync | 0x10001fbd | `FacialExpression::Action` | FacialExpression.cpp:220 | 434 | 0.138 | codegen | ours has an ebp frame, the original none; zero register, index scaling |
| lipssync | 0x100033fe | `LipsSync::Action` | LipsSync.cpp:215 | 640 | 0.113 | codegen (latent, A3-DLL-03) | frame; ours reads m_Queue.begin() after Play(), the original before it |
| lipssync | 0x10002566 | `_Tree_nod::_Node::~_Node (report symbol)` | LipsSync.cpp:453 | 9 | 1.0 | report misbinding | logic_error::what |
| movietex | 0x10001c30 | `movietex::Action` | movietex.cpp:125 | 3196 | 0.984 | codegen | stack slots of scalar locals, two commutative imul operand orders; switch table identical |
