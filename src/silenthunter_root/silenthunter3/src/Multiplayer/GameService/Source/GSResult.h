// GSResult.h - the game-service library's game result (GSResult.cpp, 0x10045450-0x100456a8; 0x114 bytes): four
// values and up to eight named entries of four values each.  GSPacker.cpp packs it, the server keeps one.  ours:
// the header and every name in it.  The empty destructor is IcfFolds.cpp's (folded into 0x100085e0).
#ifndef GSRESULT_H
#define GSRESULT_H

struct SResultEntry             // 0x20 bytes
{
    char         m_Name[16];
    unsigned int m_n[4];
};

struct SGameResult
{
    unsigned int   m_n[4];          // +0x00
    unsigned short m_nCount;        // +0x10
    SResultEntry   m_Entries[8];    // +0x14

    SGameResult();                                  // 0x10045590
    ~SGameResult();                                 // 0x100085e0 (ICF: an empty member)
    void Clear();                                   // 0x10045450
    void Copy(SGameResult *from);                   // 0x10045480
    bool Add(SResultEntry *e);                      // 0x100454c0
    bool Get(unsigned short i, SResultEntry *e);    // 0x10045500
    SResultEntry *Find(const char *name);           // 0x10045540
    bool Equals(SGameResult *o);                    // 0x100455c0
    bool SameCount(SGameResult *o)
    {
        return o && this != o && m_nCount == o->m_nCount && m_nCount <= 8;
    }
};

#endif
