// Placeholder.cpp - stands for the three C++ objects of the original link that left no trace
// in SimData.dll except their Rich header entries: the Rich header counts 18 objects of
// cl 13.10.3077 C++ (96/3077), which are the twelve TUs, three CRT objects and three unknown
// ones (no TU split is supported by the code order or the .rdata/.data ownership,
// re/docs/simdata.md).  Whatever they contained was not referenced (or was folded away), so
// their names and contents are unknown.  The layout compiles this file three times
// (Placeholder1..3.obj, SIMDATA_PLACEHOLDER = 1..3), as in MissionEngine.dll/FileManager.dll;
// with them the Rich header and link's reserved Rich slots (the PE header offset) are the
// original's.
//
// FITTED CONTENTS (not recovered source).  Code that /OPT:REF discards still takes part in
// link's /OPT:ICF sort (re/docs/link710-icf.md).  re/tools/sd_icfplace.py found two dead code
// COMDATs that give the fold groups which decide object sizes the original's survivors
// (TVector<void *>::resize and CMapPos(CMapPos *) kept in MissionObjects.obj) plus most of the
// in-object groups (refit 2026-11-03 for the eighth pass's SimData.h class order, simdata.md
// "Eighth pass"; seventh pass: (1, 64) before MissionObjects, (2, 52) before Platforms):
//   Placeholder1.obj, linked before Equipment.obj:      key (1 relocation, 16 bytes)
//   Placeholder2.obj, linked before Platforms.obj:      key (3 relocations, 106 bytes)
//   Placeholder3.obj, linked last: empty.
// Only the keys (relocation count, size) and the link positions matter; the bodies are
// arbitrary bytes, the relocations are REL32 self calls (no DIR32: .reloc's VirtualSize is
// unchanged).  Nothing here is emitted.  Refit after any change of the COMDAT set (simdata.md).

#define N1 __asm _emit 0x90
#define N4 N1 N1 N1 N1
#define N16 N4 N4 N4 N4
#if SIMDATA_PLACEHOLDER == 1
// key (1, 16): 1 call(s), nops, ret
extern "C" __declspec(naked) void SimDataFittedIcfNode16()
{
    __asm call SimDataFittedIcfNode16
    N4 N4 N1 N1
    __asm ret
}
#elif SIMDATA_PLACEHOLDER == 2
// key (3, 106): 3 call(s), nops, ret
extern "C" __declspec(naked) void SimDataFittedIcfNode106()
{
    __asm call SimDataFittedIcfNode106
    __asm call SimDataFittedIcfNode106
    __asm call SimDataFittedIcfNode106
    N16 N16 N16 N16 N16 N4 N4 N1 N1
    __asm ret
}
#endif
