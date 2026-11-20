// Placeholder.cpp - stands for an object of the original link that left no trace in
// FileManager.dll except its Rich header entry (re/docs/filemanager.md).  The Rich header
// counts 14 objects of cl 13.10.3077 C++ (96/3077): the ten TUs of this directory, three
// CRT objects, and one more.  Possibly a StdAfx.obj (TU_MAP.md); whatever it contained was
// not referenced, so its name and contents are unknown.
//
// FITTED CONTENTS (not recovered source).  Code that /OPT:REF discards still takes part in
// link's /OPT:ICF sort (re/docs/link710-icf.md), and its DIR32 fixups still count in .reloc's
// VirtualSize.  With this object linked FIRST (re/layouts/filemanager.py), two dead code
// COMDATs with the keys (1 relocation, 34 bytes) and (0 relocations, 1 byte), in this order,
// give every fold group the original's survivor (re/tools/fm_icf.py: 0 wrong groups), and a
// dead selectany table with 5 DIR32 fixups gives the original's .reloc VirtualSize 0x674 (our
// live fixups are the original's; the original's discarded code had 5 more; the REL32 of
// FmPlaceholderA's self call does not count).  Only the keys, the order and the fixup count
// matter: the bodies are arbitrary.  Nothing here is emitted.
// Refitted 2026-10-28 when ??0CIniFileRef moved behind GetIniFile in IniFile.obj (the old fit
// was (0, 6) + (0, 36); fm_icfplace.py --nodes 2).

// key (1, 34): REL32 self call
int FmPlaceholderA(int n)
{
    if (n <= 1)
        return 1;
    return n * FmPlaceholderA(n - 1);
}

// key (0, 1)
void FmPlaceholderB()
{
}

// 5 DIR32 fixups in a discarded data COMDAT (.reloc VirtualSize only)
extern "C" __declspec(selectany) void *const FmPlaceholderTable[5] = {
    (void *)FmPlaceholderA, (void *)FmPlaceholderB, (void *)FmPlaceholderA,
    (void *)FmPlaceholderB, (void *)FmPlaceholderA
};
