// Placeholder.cpp - stands for the three C++ objects of the original link that left no trace
// in SimData.dll except their Rich header entries: the Rich header counts 18 objects of
// cl 13.10.3077 C++ (96/3077), which are the twelve TUs, three CRT objects and three unknown
// ones (no TU split is supported by the code order or the .rdata/.data ownership,
// re/docs/simdata.md).  Whatever they contained was not referenced (or was folded away), so
// their names and contents are unknown.  The project compiles this file three times
// (Placeholder1..3.obj, SIMDATA_PLACEHOLDER = 1..3), as in MissionEngine.dll/FileManager.dll.
//
// The contents are not recovered source: unreferenced naked functions (self calls, nops, ret)
// left over from the byte-matching build.  /OPT:REF discards them; nothing here is emitted.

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
