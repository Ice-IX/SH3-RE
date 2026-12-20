# Feasibility study: compatibility with the Night Surface Attack project v1.25 (the "moon mod")

Date: 2026-12-16. Source: the user's download `Surface attack project v1.25.zip`, analysed statically (extracted to a
scratch folder outside the repo; nothing from it was run, and nothing from it is copied into the repository).

**Update 2026-12-20:** v1.43 (23 features, 24 hooks into sh5.act) is analysed in
[MOD_API_DESIGN.md](MOD_API_DESIGN.md#6-driving-the-design-the-night-surface-attack-project-v143). Two of its features
are already fixed natively: feature 3 below (the moon/date after a reload) is GC-16, `[Stability]
FixEnvDateAfterLoad`, and v1.43's message-net load fix is MIS-26.

## 1. What the mod is

It is a set of binary patches by Rik007. It is not a data mod. Each edition (GWX KC 2.0, OneAlex, NYGM/Fifi) ships:

- **Patched game binaries.** These are replacements for:
  - `sh3.exe`, built on GWX's H.sie-patched exe and reporting itself as v1.6E1;
  - `Kernel.dll`, `SimData.dll`, `Sound.act`, `SH3Sim.act`, `EnvSim.act` and `hsie.act`.
- **A new plugin, `sh5.act`.** It is hand-written assembly: about 12 KB of code, 2,837 instructions. Every label is exported (about 480 exports). It holds the logic of all 15 features.
- **Data.** `data/cfg/Sh-5.cfg` holds about 90 named parameters and on/off switches. There is also a separate environment/water mod, a searchlights-removed .eqp set for GWX, and Naval Academy test missions.

The 15 features are listed in the mod's PDF:

1. Moon phases and moonlight that affect detection, plus a moon chart.
2. Convoy lane spacing.
3. Fixes for moon/date bugs after a reload.
4. Northern lights.
5. Smoother weather transitions.
6. Crew night-vision detection.
7. Crash-dive depth in shallow water.
8. Depth-charge water turbulence on sensors.
9. Shallow water on sensors.
10. Near-surface on sensors.
11. Thermal layers on sensors.
12. Year-based sensor progress.
13. A sensor debug console.
14. Four variable voice commands, through shared memory with VoiceAttack.
15. The underwater-patch visual glitch below 5 m waves.

### How the patches are built

I compared each patched binary with vanilla 1.4b, or with GWX's copy for files GWX already patches:

| File | Change |
|---|---|
| Kernel.dll | 1 run, 6 bytes |
| SimData.dll | 1 hook, 3 bytes (jump into a code cave) |
| Sound.act | 1 hook, plus a new 12 KB code section |
| hsie.act | 2 bytes |
| SH3Sim.act | 12 runs, 117 bytes, plus 123 bytes in GWX's `.patch` section |
| EnvSim.act | 26 runs, 546 bytes (a code cave at the end of .text) |
| sh3.exe | 40 hook sites in .text; 4.6 KB changed in H.sie's `.pcode` area; 2.6 KB in .rdata; a new section with 0x151 bytes of trampolines |

Every hook works the same way:

1. `pushad; pushfd`.
2. Load sh5.act's base address from a fixed exe address (0x63ff50).
3. Call into sh5.act's own internal entry points.
4. `popfd; popad`, then resume the original code.

**The hook contract is the register state of the 1.4b machine code at that address.** sh5.act's handlers read the game's objects from the saved registers.

### What sh5.act depends on

sh5.act finds the modules with `GetModuleHandleA` and then uses fixed 1.4b addresses:

- about 15 sh3.exe globals by RVA, for example the game clock at 0x554a88 and a function at 0x640064;
- offsets into Kernel, EnvSim, SH3Sim and Sound;
- object field offsets, for example +0x208 and +0x36c.

It also finds some objects through the engine's ID lookup, which doesn't depend on the binary layout.

## 2. Option A: run the mod's own binaries with our build (a binary shim)

**Not feasible.**

- **Its DLLs would overwrite ours.** Installed with JSGME, the mod replaces Kernel.dll, SimData.dll, Sound.act, SH3Sim.act, EnvSim.act, hsie.act and sh3.exe with patched 1.4b copies. That removes our rebuilt modules and our fixes. A shim would have to keep our files and load only `sh5.act`.
- **Its fixed addresses would point at the wrong data.** sh5.act reads and writes sh3.exe globals and DLL data at 1.4b's RVAs. Our rebuilt sh3.exe and DLLs don't keep 1.4b's data addresses, and those addresses hold other data in our images. Remapping them would need either a 1.4b-identical data layout, which we gave up with the functional builds, or patching sh5.act itself.
- **Its hooks expect 1.4b's registers.** About 60 hook sites expect 1.4b's register allocation at specific instructions. Our compiler allocates registers differently, and VS2022 does again. Each site would need a hand-written adapter that rebuilds the expected `pushad` frame. That is fragile, and every hook would need re-checking after any recompile.
- **It can't work on x64.** sh5.act is a 32-bit DLL and can't load into the x64 build at all.
- **Other conflicts:** the mod requires two H.sie options off ("Night Vision Fix" and "Shallow-water Asdic mod"). Its sh3.exe is GWX's H.sie exe, which our native plugins replace.

## 3. Option B: implement the features natively (a compatibility layer at the configuration level)

**Feasible, with medium-to-large effort.** This is the same approach we already took for the GWX/H.sie DLLs:

- Write the 15 features as our own C++ code at the matching places in our source, each under a switch.
- Read the same `data/cfg/Sh-5.cfg` with the same parameter names, so a user's tuning file works unchanged. With no Sh-5.cfg, the features stay off and the game is 1.4b.
- It works on VC7.1, VS2022 x86 and x64 alike.

**Evidence is good.** sh5.act's exported labels name every routine and variable. The 2,837 instructions are readable, and the hook sites show where each feature attaches. The handlers are mostly self-contained float math on a few game values: light factor, fog, hydrophone/sonar sensitivity, depth, weather and date. So an emulator differential (unicorn, as in emucheck) can check our formulas against sh5.act's handlers on generated inputs. That's the same proof method we already use against 1.4b.

**Work outline (rough):**

1. Map every hook site, about 60, to a function and line in our source, and record each handler's inputs and outputs.
2. Port the handler logic. sh5.act's ~2,800 instructions come to perhaps 1,500–2,500 lines of C++, spread over Kernel/EnvSim (light, moon, fog, northern lights, weather), SH3Sim (sensors, thermal layers, DC turbulence, crash depth), SimData (convoy spacing), Sound (ambient level) and sh3.exe (date fix, console debug, voice commands).
3. Write differentials against sh5.act's handlers, plus switch-off = 1.4b tests, as for our other fixes.
4. Check the interactions with our native H.sie/Stiebler features. The mod disables two H.sie options, and its EnvSim includes Stiebler's weather fix as an option.

That is several agent rounds. Features 1, 3, 5, 6 and 8–12 carry most of the value. Feature 14 (VoiceAttack shared memory) and feature 13 (the debug console) are optional.

**Open points that are yours to decide:**

- **Permission and credit.** The package has no licence text. The PDF invites "mega-mods" to integrate the features, but that is not a licence. Reimplementing someone's mod design natively, even without copying code, should have the author's agreement and credit. We can't contact anyone, so that would be up to you.
- **Scope:** all 15 features or a subset.
- **Defaults:** off unless Sh-5.cfg is present, which is my recommendation.
- **Timing:** this adds features, which our roadmap so far keeps out of the stability and modernization stages. It fits best after stage 3, or as a separate feature branch.

## 4. Data parts of the package

These need no shim. The water/environment mod, the searchlights-removed .eqp files and the test missions are ordinary game data in 1.4b formats, which our build reads unchanged. The Sh-5.cfg tuning has no effect without the features from option B.

## 5. Conclusion

- **Option A, running the mod's patched binaries or sh5.act with our build:** not feasible. sh5.act depends on 1.4b's data addresses and register state, it would replace our DLLs if installed as shipped, and it can't load on x64.
- **Option B, native implementation that reads Sh-5.cfg:** feasible. It's a moderate-to-large feature project with a good evidence base (labelled sh5.act and an emulator differential). It depends on your decision on permission, scope and timing.
