# Mod API step 6: work plan (the scripting host, LuaJIT)

Branch SH3-Modding-API. Design: [MOD_API_DESIGN.md](MOD_API_DESIGN.md) (section 12, section 15 step 6);
decisions: [MOD_API_DECISIONS.md](MOD_API_DECISIONS.md) (3: `Scripts\<name>\mod.lua`; 8: LuaJIT pinned to one
commit). Planned 2026-12-23. The user chose the order: their testing, step 6, then step 5's 5A to 5C
([MOD_API_STEP5_WORKPLAN.md](MOD_API_STEP5_WORKPLAN.md)).

**Deferred (user, 2026-12-24): Lua scripts are put off until later; step 5's 5A to 5C come first.** The plan
stays as written for when the step is taken up; `GetRandom` (WP2) moves to step 5's 5A, so this step's API version
will be whatever comes next then.

Step 6 lets a mod be a folder of Lua scripts: no compiler, no separate x86 and x64 builds. Script mods go through
the same loading, declarations, conflict rules, save records and crash attribution as DLL mods, and reach the whole
API 0.4 (0.3 plus `GetRandom`). Scope as always: the interface; the samples reproduce no analysed mod.

## 1. Ground rules (in addition to steps 1 to 7)

- **No scripts, nothing new runs.** Without a `Scripts` folder the host never creates a Lua state; the pass-through
  tests stay as they are. The VC7.1 build compiles the host out like the rest of the API.
- **A script mod is a mod.** It gets its own mod record (id = its folder name), its own log lines, error counts,
  handlers, claims, save data and unit data, exactly as a DLL mod; every API call it makes runs with its record as
  the current mod (`CurrentScope`), so ownership, refusals and crash notes name the script mod.
- **The sandbox of design 12.4:** one Lua state per script mod; `string`, `table`, `math`, `bit` and a reduced `os`;
  no `io`, no `os.execute`, no `package.loadlib`, no `debug`, no FFI (LuaJIT built without it), no binary chunks
  (text only, so no unverified bytecode); `require` from the mod's own folder only; a memory cap per state.
- **Determinism (design 12.5, with step 5's rule).** In a simulation script (`affects_sim`): `math.random` and
  `sh3.random` draw from the mod's own stream (`GetRandom`), never the game's generator (step 5 rule "the game draws
  first"; this replaces design 12.5's "the game's random generator"); `math.randomseed` removed; `pairs` iterates in
  a sorted order, `next` hidden; `__gc` and the iteration of weak tables unavailable; LuaJIT's math goes to
  `sh3libm` (as every image's does), so x86 and x64 compute the same; reload only at mission start.
- **Repository rules** as always (LuaJIT is MIT; its archive pinned with a checksum like musl).

## 2. Where it attaches (traced for this plan)

- **Loader:** `ModLoader.cpp` already finds `Scripts\<name>\mod.lua` (`ListScriptMods`, line 72) and logs it as not
  loaded. The host replaces that line: it reads `mod.lua`'s `mod` table (name, version, author, `affects_sim`,
  the API version it needs, settings), creates the record in load order (the `[Mods]` section orders DLL and script
  mods alike) and runs the script's top level as its `SH3Mod_Init`.
- **The API table:** the host's functions read the current mod from `CurrentScope` (ModInternal.h:35), so the Lua
  binding calls `g_api`'s functions directly with the script mod's record in scope, as the test host does. Every
  event, filter and override callback a script registers is a C trampoline that enters the script's state.
- **Records:** `ModRecord` (ModInternal.h:14) has a DLL handle and the mod's `SH3ModInfo`; a script record adds its
  Lua state and folder.
- **Third-party build:** libogg, libvorbis and musl are pinned in `re/tools/data/third_party.json`, kept in
  `<tools>\third_party\_downloads` and built by `vs/thirdparty/build_third_party.py` from `build_vs.ps1`. LuaJIT
  follows the same path; its build runs its own generators (minilua, buildvm for the target's word size) and gives
  a static library per architecture.
- **Math:** `sh3_math.h` is forced into every translation unit and `vs/check_math.py` checks each image for CRT
  math. LuaJIT's interpreter calls `sin`, `exp` ... by name from its generated VM object, not through the header: the
  build gives it `sh3libm`'s functions under those names, and `check_math.py` covers sh3.exe with LuaJIT in it.
- **The hook table:** `src/tests/ModApi/hook_table.py` already builds `MOD_API_HOOKS.md` from the host's tables
  and `sh3mod.h`'s comments, and `run_tests.py` checks it is current. The Lua binding and its documentation are
  generated the same way.

## 3. Work packages

| WP | Content | Depends on |
|---|---|---|
| WP1 | LuaJIT: one v2.1 commit pinned (archive, SHA-256, size, licence in `third_party.json`; source hashes), built by `build_third_party.py` for x86 and x64 (static, `LUAJIT_DISABLE_FFI`, GC64 on x64 as default), its math routed to `sh3libm`, `check_math.py` passing; nothing linked yet | - |
| WP2 | `GetRandom(stream)` (API 0.4): a generator per mod and stream (a fixed algorithm, the same on x86 and x64), seeded from the mission's seed and the mod's id, kept in the save side file; test host coverage | - |
| WP3 | The host core (ModScript*.cpp, VS2022 only): script records, `mod.lua`, the sandboxed state (allocator with a cap, the reduced libraries, `require` from the folder, text chunks only), errors with the script's file and line in the log (repeated failures disable the mod for the session), time spent per mod and hook logged, the simulation rules (sorted `pairs`, no `next`, no `__gc`, `math.random` on `GetRandom`), reload (presentation scripts on a key binding, simulation scripts at mission start) | WP1, WP2 |
| WP4 | The Lua API, generated (a generator script next to `hook_table.py`) from `sh3mod.h` and the host's tables: `sh3.on(event, fn)`, `sh3.filter(name, fn)`, `sh3.claim(role, scope, callbacks)`, queries returning tables, actions as functions, units / contacts / groups as userdata over handles (a handle that no longer resolves gives `nil`), the payloads as read-only tables; the generated binding committed and checked current by `run_tests.py`; an API reference and an editor stub file generated too | WP3 |
| WP5 | Tests: the test host runs script mods (every call through the binding, the refusals, a script and a DLL mod on the same filter and role, a runaway loop and a memory hog stopped and named, a script error logged with its line); a simulation script's state equal on x86 and x64 (a state dump of the same mission); the pass-through tests with no scripts unchanged and with a pass-through script identical | WP4 |
| WP6 | Samples and documentation: script versions of `hud_sample` (presentation) and `prize_sample` (simulation); the guide's script chapter (the sandbox, determinism, reload, performance); the in-game check | WP5 |

Order: WP1 and WP2 (independent), then WP3 to WP6. Each WP committed on its own and listed here when done.

## 4. Not in step 6

- The automatic settings page (design 11.5): a script's settings are read from its folder's ini (`ReadConfig`), as
  a DLL mod's are.
- Mod-to-mod services (design 11.6) and the safe output channels for scripts (12.3).
- Scripts in multiplayer: script mods follow DLL mods' rules (presentation only in multiplayer).
- Step 5's additions: they reach Lua by regenerating the binding.

## 5. Risks

- **A runaway loop in compiled code.** LuaJIT honours the instruction-count hook only in the interpreter; a loop the
  JIT has compiled never returns to it. The plan (decision 3): the JIT stays on, the hook catches what it can, and a
  script stuck in a compiled loop is a hang named by the host (as a stuck DLL mod would be).
- **String-hash randomisation** in recent LuaJIT 2.1 commits changes `pairs` order between runs: harmless in
  simulation states (sorted `pairs`), to keep in mind in presentation states.
- **LuaJIT's VM is hand-written assembly per architecture,** so x86 and x64 differ in code but not in IEEE results;
  the x86/x64 state test (WP5) is the check.
- **32-bit address space:** each state is capped and the total logged.

## 6. Decisions

Answered by the user on 2026-12-24, before deferring the step: 1, the host in sh3.exe; 3, the JIT on. The rest
stay open until the step is taken up.

The questions as they were put (recommendations first):

1. **Where the host lives:** in sh3.exe (ModApi, LuaJIT linked statically, about half a megabyte, VS2022 builds
   only); recommended, because the binding calls the host's table with the script mod in scope and nothing else has
   to ship. Alternative: a separate DLL loaded only when a `Scripts` folder exists.
2. **The LuaJIT commit:** the head of the v2.1 branch when WP1 starts, archived and hashed; FFI off, everything else
   at LuaJIT's defaults.
3. **The JIT:** on (the reason LuaJIT was chosen), with the runaway limit of section 5; alternative: interpreter only
   for scripts (every runaway caught, several times slower).
4. **Random numbers:** `math.random` on the mod's own stream (`GetRandom`), not the game's generator, so scripts keep
   step 5's rule; this replaces design 12.5's sentence.
5. **The binding generated** from `sh3mod.h` and committed, checked current by `run_tests.py` (as the hook table).
6. **Samples:** script versions of `hud_sample` and `prize_sample`.
7. **Reload:** presentation scripts on a host key binding (and on file change when the ini asks), simulation
   scripts only at mission start.
