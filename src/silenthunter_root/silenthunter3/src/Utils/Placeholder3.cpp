// Placeholder3.cpp - stands for an object of the original link that left no trace in Utils.dll
// except its Rich header entry.  The Rich header counts 19 C++ objects (96/3077): 13 TUs with
// code, 3 CRT objects, StdAfx.obj, RuntimeCtl.obj and this one (see docs/missionengine.md,
// Placeholder.cpp).  Its name and contents are unknown: nothing of it survived /OPT:REF.
//
// FITTED CONTENTS (not recovered source).  Code that /OPT:REF discards still takes part in
// link's /OPT:ICF sort (re/docs/link710-icf.md).  With this object linked FIRST
// (re/layouts/utils.py), one dead code COMDAT with the key (1 relocation, 30 bytes) gives every
// fold group the original's survivor (re/tools/ut_icf.py: 0 wrong groups against ut_icf_want.json,
// which icf_want_from_image.py derives from the original image; found with
// re/tools/ut_icfplace.py --drop-obj Placeholder3; refitted after every code COMDAT change, last on
// 2026-10-28 after the InitManager PCH emission-order change moved the std exception dtor group:
// (1, 29/30/45/46/82/83), (2, 29) or (3, 76/77/127/128) in front of DatStream.obj.  The relocation
// must not be a DIR32: link counts discarded DIR32 fixups in .reloc's VirtualSize.  Earlier fits,
// after the CBBoxFinder ctor move: (0, 21) in front of DatStream.obj, or (0, 23) in
// front of Log/VarSet, or 2-relocation keys at the end / in front of TimeCompr).  Only the key and the position matter:
// the body is arbitrary.  Nothing here is emitted.

void WriteLog(const char *fmt, ...);     // Log.cpp: a rel32 call (no DIR32, no .reloc entry)

// key (1, 30)
void UtPlaceholderA(int a, int b, int c)
{
    WriteLog(0, (a + b) * c + 100);
}
