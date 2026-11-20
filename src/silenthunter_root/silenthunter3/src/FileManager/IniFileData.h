// IniFileData.h - CIniFile's internal data (FileManager.dll, IniFile TU only).
//
// Shared by IniFile.cpp (FM-A, functions < 0x10005000) and IniFile_hi.cpp (FM-B); when the
// two are merged into one IniFile.cpp for the relink, this goes to the top of that file.
// Include after FileManager.h (FM_USE_INIFILE), Kernel.h and EngOperators.h: the
// std::multimap allocator must see the engine operator new (EngAlloc(n, 0, 0)).
#ifndef FILEMANAGER_INIFILEDATA_H
#define FILEMANAGER_INIFILEDATA_H

#include <map>

// One "key=value ;comment" line (0x14 bytes, EngAlloc'd).  A comment-only line is an entry
// with key and value 0; DeleteEntry also leaves such an empty entry in the list.  In a
// crypted file the strings are kept EncodeString-scrambled in memory, and the hashes are
// those of the scrambled strings (lookups scramble the requested name first).
struct CIniFile::strEntry
{
    char     *key;        // +0x00
    char     *value;      // +0x04
    char     *comment;    // +0x08
    int       hash;       // +0x0C  IniHash(key)
    strEntry *next;       // +0x10
};

// One "[name] ;comment" section (0x14 bytes, EngAlloc'd).  Sections are kept in file order
// (m_pSections list) and indexed by hash in m_pData.  A comment line before the first
// section creates a nameless section.
struct CIniFile::strSection
{
    char       *name;     // +0x00  (encoded when the file is crypted)
    char       *comment;  // +0x04
    int         hash;     // +0x08  IniHash(name)
    strEntry   *entries;  // +0x0C
    strSection *next;     // +0x10
};

// CIniFile::m_pData: section index by hash (0xc bytes; nodes 0x18 bytes).  Its <xtree>
// members are emitted in IniFile.obj (0x10004cf0 _Rrotate, 0x100051a0-0x1000565f,
// 0x10005940 insert); erase(iterator)/_Inc fold (ICF) with BigFile's map.
typedef std::multimap<int, CIniFile::strSection *> TIniSectionMap;

// Name hash h = h * 33 + c (case-sensitive: ini names are matched exactly).
// 0x10004260 (out of line in AddEntry/FindSectionEntry, inlined elsewhere).  `inline`, not
// `static`: a static copy gets a register calling convention (FM-A).
inline int IniHash(char const *s)
{
    int h = 0;
    while (*s)
        h = h * 33 + *s++;
    return h;
}

// CIniFile::inilist element (0x28 bytes, own vftable 0x1000962c whose other slots are
// sRefTarget's): named by the file, the CIniFile pointer kept in ID[0].
struct CIniFileRef : public sRefTarget
{
    CIniFileRef(sRuntimeInstance **l);   // inline, defined after GetIniFile (IniFile.cpp)
};

#endif // FILEMANAGER_INIFILEDATA_H
