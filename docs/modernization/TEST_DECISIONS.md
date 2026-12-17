# Test round 1 and 2: decisions needed

These are the findings from the T3–T7 test rounds (2026-12-15/16) that need your decision. Each item gives the
finding, the choices, and my recommendation. Write your answer after "Answer:": a choice letter, "rec" to take
the recommendation, or your own text. Anything left blank stays as it is now.

Behaviour is proven from the original 1.4b binaries only. Nothing below has been changed yet.

---

## A. Our own additions

### 1. F1: invalid values of 1/0 switches (150 entries in cp.tsv)

An invalid value such as "zzz" or "2" turns a 1/0 switch on (StabSwitchValue). The documentation says an
invalid value keeps the default.

- a) Change the code: an invalid value keeps the default, as documented.
- b) Change the documentation: any value except 0 turns the switch on.

**Recommendation: a.** A typo should not silently turn a fix on or off, and it matches the rule in 3 and 5.

Answer: rec

### 2. F2: Debug.MessageLog read two ways

SimData (SimIdLog.h) reads MessageLog as a number, so "on", "true" and "yes" leave SimDataIDs.log off.
MessageNet reads the same key with StabSwitchValue, so the same values turn MessageNet.log on.

- a) SimData uses the same reader as MessageNet, so both logs follow the documented 1/0/on/off rules.
- b) Document the difference.

**Recommendation: a.**

Answer: rec

### 3. F3: non-integer values for StateDumpSeconds and RandomLog

These take the integer part, so "1.5" gives 1.

- a) Refuse a non-integer value and keep the default.
- b) Document that the integer part is used.

**Recommendation: a.** It's the same rule as 1.

Answer: rec

### 4. F4: RandomLog above 2147483647

The documented range is 0..4294967295. Above 2147483647, VC7.1 turns the log off and VS2022 caps the value.

- a) Read the value as unsigned, so both builds accept the full documented range.
- b) Document both behaviours.

**Recommendation: a.**

Answer: rec

### 5. F5: Display.AntiAliasing out of range

An out-of-range value keeps the default; RESOLUTION.md says it is clamped.

- a) Change the documentation to "keeps the default".
- b) Change the code to clamp.

**Recommendation: a.** It's consistent with 1 and 3: an invalid value keeps the default.

Answer: rec

### 6. FA-3: OneAlex smoke-on-horizon speech

OneAlex ships `WaO_K_Smoke_Horizon.ogg`; the game asks for `WaO_K_SmokeHorizon`, so the line is never spoken.
1.4b with OneAlex's own DLLs misses it too.

- a) Also accept the OneAlex spelling when our name is missing.
- b) Ship our own `WaO_K_SmokeHorizon.ogg`.
- c) Document it only.

**Recommendation: a.** No new file to ship, and nothing changes when the expected file exists.

Answer: c, this is a OneAlex-unique bug that affects the original game too and is out of scope for us

### 7. FA-2: CmdMatch fix changes behaviour

The stability fix compares the letters of two names; 1.4b matches any two names of equal length. That is a
behaviour change, not just a crash fix.

- a) Keep the letter comparison and record it in GAMEPLAY_FIXES.md as a behaviour change.
- b) Cut the fix back to the crash part only, so equal-length names match as in 1.4b.

**Recommendation: a.** 1.4b's matching is clearly unintended and can pick the wrong command.

Answer: rec

### 8. StateDump labels

The three keys labelled `campaignDay` are the crew counts by health (CountCrewGrades, sh3 0x440180, at +0x6c /
+0x70 / +0x74).

- a) Correct the labels.
- b) Leave them.

**Recommendation: a.** This is our debug output, so nothing in the game changes.

Answer: rec

---

## B. 1.4b bugs we reproduce

### 9. CMapTools::Serialize stack overrun

1.4b (sh3.exe 0x4ac7c0) reads a string from a save or from a multiplayer peer into an 8-byte stack buffer with no
bound. A longer string overruns the stack.

- a) New stability fix (bounded read, refuse longer strings), default on.
- b) Leave as 1.4b.

**Recommendation: a.**

Answer: rec

### 10. sShipCmdMsg: ship shafts never arrive in multiplayer

The shaft count (+0x44) is not serialized (SH3Sim.act 0x10025980 / 0x100259a8). The sender writes 17 bytes; a
receiver with m_nShafts 0 reads 9, so the shaft values never arrive.

- a) Fix the receiver to read the shafts the sender already writes, under a switch, default on. A 1.4b sender
  stays compatible, because it already writes the 17 bytes.
- b) Leave as 1.4b.

**Recommendation: a.**

Answer: rec

### 11. FA-sim-1: radio message leftover text

In CRadioMessageList::Load, a line without a text shows the leftover of the previous line (g_szRadioLine+25).
Ours does the same.

- a) New fix: a line without a text shows nothing, default on.
- b) Leave as 1.4b.

**Recommendation: a.** It's low risk and visible to the player.

Answer: rec

### 12. Broken files load silently

- A crew file cut in half loads silently.
- A .mis that is cut short, random or missing loads with no error.
- A replay's cut last chunk is dropped silently, and replays have no checksum.
- A .dte save date has no range check (month 13 and hour 25 load).
- In gameplay settings, a value other than true/false loads as off, and a short AlwaysAutotargeting list fills
  with 0s.

- a) Handle these in the snapshot-save work (validation and errors there).
- b) Fix them now.
- c) Leave as 1.4b.

**Recommendation: a.**

Answer: b

### 13. ContactSample saved with its raw vtable pointer

sUnitContact::Serialize writes ContactSample[3] raw (0xc0 bytes, sh3.exe 0x4b3c41), including CEarthCoords' vtable
pointer. That blocks x64 save compatibility.

- a) Solve it in the snapshot-save work (already planned before x64).
- b) Fix it now.

**Recommendation: a.**

Answer: b

Follow-up (2026-12-16, the x64 layout round): with FixContactSampleFields=0 an x86 build still read the raw block and
took an x64 save's 0 as the vftable pointer. Decided: a load reads the field form whatever the switch; the switch only
chooses how an x86 build writes.

### 14. Smaller 1.4b quirks

- The ini writer loses comments that contain "|" (4 shipped files) and doesn't escape `[ ] ; = |`.
- Crew floats lose precision through %f.
- The editor-only CPlatform::Save (SIMDATA 0x1000dc50) crashes on 2 shipped units and loses air groups on 18.

- a) Record them and leave them.
- b) Fix some of them (name which).

**Recommendation: a.**

Answer: rec

---

## C. Float precision

### 15. FNSIM-3: cmdr_AIShip::AvoidCollisions terrain probe

1.4b rounds the probe point (px, pz) to float (0x1001d88e / 0x1001d8b5 / 0x1001d8d0); ours keeps it at x87
precision. The doubles passed to the terrain height lookup differ in the low bits, and on extreme inputs only 1.4b
overflows to inf. This is the one that can change a result. It is the last open entry in functions.tsv.

- a) Restore 1.4b's float rounding there.
- b) Accept the difference.

**Recommendation: a.**

Answer: rec

### 16. FN-DLL-01, FNSIM-2, FNSIM-4: 1–3 ulp differences

- FN-DLL-01: Particles UpdateBitmapParticle, 1–3 ulp in the positions.
- FNSIM-2: CMoveConstraint::Constrain, 1 ulp.
- FNSIM-4: _SimMan::Update, 1 ulp in s_aWaves for some dt.

In each, 1.4b rounds an intermediate to float and ours keeps it in an x87 register.

- a) Accept them as codegen differences (they change again with SSE2).
- b) Restore 1.4b's rounding in each.

**Recommendation: a.**

Answer: b

### 17. FA-krn-1: sFloatArrayController::Reset

On its masked path with a value range, the last short is 1 LSB off 1.4b, even with the fixes off.

- a) Accept it.
- b) Investigate and match 1.4b.

**Recommendation: a.**

Answer: rec

### 18. T7-F1: FixGridSquareNumbers off

With the switch off, an out-of-range index into a local table reads neighbouring stack words, which are laid out
differently in our build. 1.4b reads garbage there too, and the switch on fixes it.

- a) Accept it.
- b) Something else.

**Recommendation: a.**

Answer: rec

---

## D. Added 2026-12-16 (round 3: realistic inputs now reach this code)

### 19. Kernel!sBiCubicEvaluator::ComputeMeshNormals: at most 6e-8

On realistic meshes, the x and z of our normals differ from 1.4b by at most 6e-8 absolute (up to 85 ulp on values
near 0) from the second smoothing iteration on.
In the face loop 0x1000c2f2–0x1000c492, 1.4b keeps a per-vertex sum in an x87 register (`faddp st(2)` at
0x1000c47e); ours rounds it to a float local on every face. Before round 3 the generated meshes never reached this
loop. It is the same class as 16, but here 1.4b keeps the extra precision and ours rounds.

- a) Restore 1.4b's behaviour, keeping the sum unrounded (as decided for 16).
- b) Accept the difference.

**Recommendation: a**, consistent with your answer to 16.

Answer: rec

### 20. SimData!CMission::AddUnitsToGroupFromRandomEntry: EngAlloc line number

The inlined StrDup (SimData/SimExternalData.h) passes `__LINE__` to EngAlloc: 112 in 1.4b (0x1000a519), 69 in ours.
The header's own comment says every StrDup copy passes 112. It is only the debug tag of the allocation; nothing
in the game reads it.

- a) Make ours pass 112, for example with a literal 112 in that call and a comment on why.
- b) Accept the difference.

**Recommendation: a.** It's a one-line change with no risk, and it removes a known difference from the tests.

Answer: rec
