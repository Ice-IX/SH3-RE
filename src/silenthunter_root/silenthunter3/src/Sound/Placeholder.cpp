// Placeholder.cpp - FITTED (not recovered source), for the from-source link only
// (re/layouts/sound_src.py); it has no annotations, so the hybrid relink (re/layouts/sound.py)
// splices nothing from it.
//
// The original's Rich header counts 141 import records (Import0) for the 134 imports it keeps:
// 7 imports were referenced only by functions /OPT:REF discarded (phantoms, docs/sound.md).  Which
// functions and which imports those were is unknown: the hybrid's fit (tools/cb_phsearch.py) puts
// 3 in KERNEL32, 2 in MSVCR71 and 2 in WINMM.  This object stands for their discarded callers: one
// unreferenced function (/O2 implies /Gy, so /OPT:REF drops it).  The callees are exports of those
// DLLs that Sound.act does not import; they are not evidence.
#include <windows.h>
#include <mmsystem.h>
#include <string.h>
#pragma function(strlen, strcmp)

int SndPhantomImports(char *a, char *b, HMMIO h)
{
    HMODULE m = GetModuleHandleA(a);
    if (!m)
        m = LoadLibraryA(a);
    FARPROC p = GetProcAddress(m, b);
    mmioWrite(h, a, (LONG)strlen(a));
    mmioCreateChunk(h, 0, 0);
    return strcmp(a, b) + (p != 0);
}
