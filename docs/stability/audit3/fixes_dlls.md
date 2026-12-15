# Audit 3: fixes in the DLL sources (fixes_dlls)

2026-11-27. Source paths are under `src/silenthunter_root/silenthunter3/src/`. Nothing was built as a project
and no test suite was run. Each changed TU was compiled alone into a scratch directory (`sh3match.compile_tu`
with the project's build.json, with and without `STAB_ENABLED`); where it says "object code checked" the
function was disassembled from that scratch object. The original images were read with capstone from
`E:\SH3\vanilla\steam` (read only). Not committed.

## Reconstruction errors (restored, no switch, not gated)

### A3-KES-03: `SoundSourceCtl::IsEnded` compares the bits of two stored floats

- Checked ("not checked" list):
  - Precision in force in the game: cannot be measured here (the game must not be run). The fix does not
    depend on it: with both values stored as floats the result is the original's at every precision.
  - Callers of `IsEnded` through the vtable in other images: none. The sources of all 27 images have no
    `IsEnded` call outside `Sound/` (`CPlaylist::Update` and `CPlaylist::Message` case 5 are the only ones).
- Changed: `Sound/SSource.cpp:498-507`. Both results go to `float` locals whose bytes are copied to
  `unsigned int` with `memcpy` and compared (no pointer aliasing).
- Object code checked: `fstp dword [esp+4]` after GetPlayPos, `fstp dword [esp+8]` after GetPlaySize,
  `mov ecx / mov edx / xor eax,eax / cmp ecx,edx / sete al`: the original's sequence (0x1000818c-ab), 67 bytes.

### A3-KES-01: `CPlaylist::PrepareSound` stores its second argument

- Checked: the original's store re-read (0x10001bf7 `mov eax,[esp+0x18]`, 0x10001c07 `mov [esi+0x2b0],eax`).
  Not settled: `Rewind` 0x10004730 and `Clear` were not disassembled (they decide how long the lead-in of a
  non-prefilled track is, not what the fix is). The fix is the restoration either way.
- Changed: `Sound/Playlist.cpp:54` (`int prefill`), `:80` (`s->m_n2B0 = prefill;`), `:533` (comment);
  `Sound/Playlist.h:128` (parameter name and comment). Object code checked: `mov edx,[esp+0x18]` /
  `mov [esi+0x2b0],edx`.
- Docs corrected: `re/archive/docs/sound.md` (lines 216, 345, 353-354), `docs/dll-rebuild/P11.md` (:165 and item 9
  at :203-204, which said the callee ignores the argument).

### A3-COL-01: `OnImpact` stores the terrain normal in `m_vDir`

- Checked: the original's stores re-read (0x10009f0e / 1d / 21 write esp+0x38 / 0x3c / 0x40 = h+0x24).
  The "not compiled" item: compiled; our object now stores to `[esp+0x38]`, `[esp+0x3c]`, `[esp+0x40]`.
- Changed: `SH3Collisions/SH3CollisionEffects.cpp:325-327`.

### A3-SIM-01: the tube messages carry the raw tube byte

- Checked:
  - Original stores re-read (0x1002b7c2, 0x1002b7fd, 0x1002b8a4: `mov al,[esp+0x10]` / `mov [esi+0x38],al`).
  - "A rebuild to confirm": the TU compiled alone; the three stores are plain byte stores now (the remaining
    `setne` is `m_b39 = p2 != 0`).
  - "Whether a periodic SerializeState resync exists": no. `CSimSubTorpedoNet::SerializeState`
    (`SH3Sim/SubTorpedoSys.cpp:1124`) is reached only through `CSimNetCtl::Serialize` (`SimNet.cpp:320-342`),
    the full state for a joining machine or a save (`SimNet.cpp:17`); nothing sends it periodically. So the
    wrong tube states on a mirror stayed until then.
- Changed: `SH3Sim/SubTorpedoSys.cpp:1034`, `:1039`, `:1055` (`*(char *)&x->m_b38 = (char)p1;`, the form
  KGun.cpp already uses).

### A3-COL-02: `<cargo>ForceMultiplyer` is not read (plus category B switch FixZonesForceMultiplier)

- Checked:
  - msvcr71 printing "(null)" for a NULL `%s`: the string `(null)` is in `vanilla\steam\msvcr71.dll` (one
    occurrence, the CRT's null string of `_output`). Not run. The low dword of (double)2.0 and 1.0 is 0, so
    `%s` gets NULL for all three cargo types.
  - `SaveConfig` callers: only `CZonesPropsData::Message` case `MSG_ZP_SAVE` (7001), and no source of any
    image sends 7001 (the zones editor's message). It writes the factors in memory under the real key names,
    so with the switch off it would write 2 / 1 / 1; unchanged, the original does the same.
  - Both Zones.cfg files re-read: stock `AmmoForceMultiplyer=4.0` (:2698), `FuelForceMultiplyer=0.5`
    (:2700); GWX 1.5 (:3007) and 0.5 (:3009); neither has a `(null)ForceMultiplyer` key.
- Changed: `SH3Collisions/SH3ZonesProps.cpp:477-489`. Without the switch the key read is the literal
  `"(null)ForceMultiplyer"` with the current factor as the default: the original's behaviour for every file
  (the factors stay Ammo 2, Fuel 1, Custom 1) without its undefined `sprintf`. With
  `FixZonesForceMultiplier` on, the key is `<cargo>ForceMultiplyer` as before this fix. `:17` declares the
  switch, `:365-367` the layout comment.
- Left: `docs/mechanics/sh3collisions.md:72` describes the key as honoured; not in my files.

### A3-COL-08: `ApplyDamage`'s `zones` starts at 0

- No open items. Verification calls it a reconstruction error (the original zeroes the slot before the
  branches), so it is not gated.
- Changed: `SH3Collisions/ColisionableObject.cpp:933` (`CZonesCtrl *zones = 0;`).

### V-02: `CZoneState::SetDamage` returns 0 for a NaN sum

- Checked: the original re-read (0x10007255 `fcom 1.0` / `test ah,0x41` / `jne` to the 0.0 load).
- Changed: `SH3Collisions/DamageEffects.cpp:1029-1032` (`if (l + damage > 1.0f) rest = ...; else rest = 0;`).
  Finite input: unchanged.

## Defects of our stage-2 code

### A3-SIDE-01 (MP-101): the master leaving ends with reason 5 again

- Checked:
  - String 0xc0d: stock `data\Menu\en_menu.txt:1816` `3085=Server closed`.
  - "The server really sends PlayerLeft(master) before closing": partly. `GameServer.cpp:807-827` sends
    PlayerLeft to all for every player whose connection died, the master's included. Whether a hosting
    player's own shutdown produces that message before the TCP close was not settled by reading. It does not
    decide the fix: both paths now end with reason 5, as in 1.4b.
- Changed: `Multiplayer/Client.cpp:799` (`STAB_DO(m_bConnected = false)` only) and `:1407` (the `-666`
  branch removed; the original lines set 5 and disconnect after `Process` has returned).

### A3-SIDE-02 (COL-26): real limits, and the refused hit keeps its three random draws

- Checked:
  - Texcoord counts of the meshes (all 736 stock and 1921 GWX `.dat` files parsed, geometry chunks): the
    largest stock unit mesh has 7847 texcoords (NSS_Uboat21), so the old bound left about 24900 decal
    vertices there. **GWX has unit meshes far above the old bound**: `Sea\NCVE_Bogue`, `NCVE_Casablanca`,
    `NCVE_Attacker` have meshes with 64424 and 64022 texcoords. If such a mesh carries VisualDamage, the old
    `> 32767` test refused every decal on it from the first hit, where 1.4b drew them. With the corrected
    bound 1112 decal vertices fit. Which of those meshes has a VisualDamage controller was not looked up.
  - Per-hit vertex count: data dependent (the vertices of the faces within the damage range); at most the
    mesh's vertex count (stock units up to 14900, GWX 32212). Not measured further.
  - Another 16-bit limit in the Kernel for the decal object: none found. Every read of the texcoord index
    goes through `GEO_TCINDEX` (`unsigned short *`, `OTLENG_dx.CPP:29`; uses at :1606, :1611, :1643, :1648,
    :2654, :2825-2849). The draw-list builder splits a batch at 0x10000 vertices with the fixes on (`:2596`).
    `faceFlags` is read as an unsigned byte everywhere (`:1529`, `:2532`, `Object.cpp:224`).
- Changed: `EnvSim/VisualDamage.cpp:186`: `numMaterials >= 256`, sum `> 65536`, and three `Random32()` calls
  before the refusal returns.
- Not changed: `unsigned short nVerts` still wraps for a hull with more than 65535 used vertices (in the
  original too; no stock or GWX mesh has that many vertices).

### A3-SIDE-03 (COL-78): FixReflectionClipRestore corrected, default 0

- Checked:
  - "Whether any stock object has both controllers": no stock and no GWX data file names a `ClipPlane`
    controller at all (name search over both data trees; `WaterReflection` is named in 87 stock files, so
    controllers are stored by name), and no code creates one. The documented case exists for mods only.
  - "Which stock materials carry the alpha-test flag on reflected objects": not surveyed. It no longer
    matters: the corrected fix writes every material that did not hold the ClipPlane texture exactly as the
    original does (0 / false).
- Changed: `SH3Controllers/WaterReflection.cpp:6` (default 0), `:88-100` (AfterRender), `:190-214`
  (BeforeRender), both constructors; `SH3Controllers/WaterReflection.h:25-32` (new member `m_bStage2Ours`).
  - BeforeRender records, per material, whether stage 2 holds the "ClipPlane" texture (the same texture
    object as ours, so `== m_pTexture` is exactly that case, the one the first version skipped), and its
    alpha-test flag. It records only when our own write is not pending (`m_bStage2Ours`), so a leftover of
    our own write is not taken for ClipPlane's.
  - AfterRender restores `{texture, flag}` for those materials and writes 0 / false for all others.
  - Narrower than verification's proposal on purpose: a stage-2 texture other than the ClipPlane texture
    is cleared as in 1.4b, because our pass also replaces that stage's texture function and a pointer
    restore alone would not bring the material back.
- Not run; the effect needs a mod object with both controllers.

### A3-FIX-03: `~SdMusic` has a cut-off again; the handle is per object

- Checked: "whether `SHSound::Action` can see `dt == 0` twice": not settled by reading (`SHSound.cpp:245`
  creates SonarCtl and Music on every `dt == 0.0f` call; which engine calls pass 0 was not traced). The fix
  does not depend on it: each music object now owns its handle.
- Changed: `SH3Sound/SdMusic.cpp`:
  - `:70-74` new member `m_StabLoad` (a handle in a small struct whose copy constructor gives 0, so a
    `TRuntime::Clone` copy does not share the handle); the two statics are gone.
  - `:281-300` destructor: with the fixes on the wait ends when `m_bLoaded` is set, when the object's loader
    thread has ended, when the object has no loader thread (a copy made during a load), or after 2000 x 15 ms
    = 30 s. `Enabled=0`: 200 x 15 ms as the original.
  - `:520-526` StartLoad keeps the handle in the object.
- **Risk kept, as asked:** when the cut-off fires with a live loader, the loader later writes to the freed
  object (the original's behaviour after 3 s). Verification advised against a cut-off for that reason. It
  needs a file read blocked for 30 s. No new import (the cut-off counts iterations).

## Small category A

- **A3-KES-02** (our MSAA code, no original path, not gated): `Kernel/KernelImpl_D3D.h:156` `MS_PRESENT` tests
  `MsRequest | MsActive`; `Kernel/MultiSample.cpp:314-322` `MS_Frame` resolves the frame, then destroys the
  target and sets the status to off when the request was withdrawn (not while a texture target is set).
  Not run. The second hole verification mentions (a changed non-zero count is ignored until the next reset)
  is left.
- **A3-SIDE-13** (KRN-05): `Kernel/Load.cpp:650-655`: with the fixes on, a newly allocated colour array is
  filled with opaque white past the chunk's colours. Checked "whether any stock / GWX .dat has such a chunk":
  none. Of 10641 stock and 25750 GWX object chunks, 63 and 60 have vertex colours and every one has exactly
  `numVertices` of them. An existing array keeps its old entries (KRN-05 as before).

## Confirmed in my directories, not changed

- A3-DLL-03 (LipsSync queue order), A3-SIDE-16 (LAN list copy), A3-COL-03 (log text) and the precision /
  NaN-only rows (A3-COL-04..07, -09, A3-KES-04..07, A3-DLL-01, -02): verification section 3.4 suggests no
  action.
- A3-SIDE-08, -09 (FileManager ini line, playlist preload): no stock or GWX trigger, no action suggested.

## Docs (wording)

"Exact at the game's 24-bit precision" is corrected to "1-ulp differences, live at the game's 64-bit
precision; accepted", with a pointer to verification.md section 2, in `docs/dll-rebuild/`:
DLL_OVERVIEW.md (:220), P4.md (:48, :84-86, :263), P6.md (:161), P7.md (:174-176, :184-185), P8.md (:12, :193),
K1.md (:27-29), K4.md (:39-41), P11.md (:190; also the IsEnded and PrepareSound rows), EOS1_eosB.md (:81,
:196). The test records at 0x007f are unchanged; only the claim that 24-bit is the game's mode.

## Switches (for dist/communitypatches.ini and the stability docs)

| switch | default | finding | ini comment |
|---|---|---|---|
| `FixZonesForceMultiplier` (new) | 0 | A3-COL-02 | Honour Zones.cfg's AmmoForceMultiplyer / FuelForceMultiplyer / CustomForceMultiplyer (1.4b never reads them and always uses Ammo 2, Fuel 1, Custom 1; stock has 4.0 / 0.5, GWX 1.5 / 0.5). Changes cargo explosion force and radius. |
| `FixReflectionClipRestore` (changed) | 0 (was 1) | A3-SIDE-03 (COL-78) | An object with both a ClipPlane and a WaterReflection controller keeps its ClipPlane clipping after a reflection pass. Mods only: no stock or GWX object has a ClipPlane controller. |

`re/tests/test_stab_switches.py` compares code, ini and list, so it fails until both rows are in.
