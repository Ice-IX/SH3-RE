# Float faithfulness: the stage-2 code computes the original's float results again

The functional build computes the game's float results as the shipped 1.4b binaries do. The x87 runs at
64-bit precision in the game (`_PC_64`: DoFrame sets it every frame), so a value the original kept in an
80-bit register and our build stores to a float or a double slot and reloads differs in its last bits,
and with it a threshold test, a stored position, a gun solution. An audit (2026-11-29) found two classes:

* **(a) perturbed by the stage-2 code with every switch off** (about 24 functions, bit-exact with the
  original at the end of stage 1). The mechanism: `StabOn()`, a `StabSw_*` read or a `cp::` hook was a CALL
  inside a float value's live range, and VC7.1 empties the x87 stack around a call. Fixed by the structural
  change below and by small rewrites of the functions where a fix's own code still forced a spill.
* **(b) the stage-1 residue** ("Differences confirmed but not restored" in
  [STABILITY_FIXES.md](STABILITY_FIXES.md#differences-confirmed-but-not-restored)): reconstruction
  differences of rounding, restored where a cheap exact form exists.

The switches keep their meaning: a fix that is on computes what it computed before. Only the paths of the
original (the fixes off) and the rounding around the checks changed.

## 1. The structural change: switch checks are memory reads

`Stability/Stability.h` (2026-11-29):

* `StabOn()` and `STAB_FIX(Name)` read a plain `volatile int`; there is no call on any path. Before, both
  were lazy (`if (s < 0) s = Read();`), and the cold call made cl spill every live x87 value on the hot path
  too.
* Every value is read once, **before any game code runs**, by a CRT initializer that Stability.h places in
  the section `.CRT$XCL` (`STAB_CRT_INIT`, the section `#pragma init_seg(lib)` uses). The C runtime calls the
  `.CRT$XC*` pointers in name order, so these run before every C++ static constructor (`.CRT$XCU`):
  * **sh3.exe**: before the static objects of WinMain's TUs (Sensors.cfg's `g_SensorsConfig` reads
    `IniParserFix` through FileManager before WinMain: FileManager.dll's own values are already set, see
    below). `g_stabEnabled` is set by Stability.cpp's initializer; each `STAB_SWITCH` file's initializer asks
    `StabEnabledRead()` itself, so the order of the initializers does not matter.
  * **a DLL**: in its DllMain (process attach, under the loader lock), before the DLL's own constructors.
    The initializer calls the exe's `SH3_StabilityEnabled` / `SH3_StabilitySwitch` exports through
    `GetProcAddress(GetModuleHandleA(NULL), ...)`, as before. For a DLL sh3.exe imports statically
    (Kernel.dll, FileManager.dll, ...) this runs **before sh3.exe's own C runtime is initialised**: the
    exports use only constant-initialised statics (`s_stabOn = -1`, the ini path buffer) and functions of
    kernel32 (GetModuleFileNameA, GetPrivateProfileStringA) and MSVCR71 (sprintf, initialised before the
    DLLs that import it), so that is safe. An exe without the exports (an original sh3.exe): Enabled 1 and
    every switch its default, as before.
* The variables start at 0, the original paths, and are `volatile`: cl assumes a file's statics still hold
  their constant initial values while it inlines that file's dynamic initializers (measured with VC7.1: a
  constructor inlined into the initializer read `push -1` instead of the variable), which would fold a
  switch read made by a static constructor.
* The exe's `SH3_StabilitySwitch` still reads the ini at each request (tests, old key names: unchanged).

Community-patch hooks that return their float argument when their option is off now test the option
inline and call only when it is on (`CPHsieCrew.h` `CP_BARRACKS_DECAY_STEP` / `CP_BARRACKS_ITEM_HOURS`,
`CPStieblerSim.h` `CP_WEATHER_METER`, `CPTycho.h` `CP_TYCHO_RHOMB`).

Checked: `src/tests/Stability` (`test_stab_switch`: a static constructor sees the switch values, the exe is
asked exactly once per switch; `test_stab_exe_switch`: a static of the exe sees `g_stabEnabled`), every
built image's `?StabInit*` initializers are in its `__xc_a..__xc_z` table, and every DLL's entry point is the
CRT's `_DllMainCRTStartup` (which runs that table).
