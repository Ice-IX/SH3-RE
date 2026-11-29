// LipsSyncMng.h - LipsSyncMng (LipsSync.act; names reconstructed): one instance ("LipsSyncMng"
// class, found again by its ID) holds the mouth key files of the phrases (Load: the name, its NUL,
// followed by {float time, int target} pairs).  Not part of the precompiled header.
#ifndef LIPSSYNC_LIPSSYNCMNG_H
#define LIPSSYNC_LIPSSYNCMNG_H

#include "LipsSyncCtl.h"
#ifndef SH3_STL_PAD    // VC7.1: empty (VS2022: vs/shared/toolchain_check.h)
#define SH3_STL_PAD
#endif

// One mouth key of a phrase.
struct SMouthKey
{
    float          m_fTime;         // +0x00
    unsigned short m_nTarget;       // +0x04 morph target + 1 (0: neutral)
};

class CPhrase
{
public:
    int        m_nKeys;             // +0x00
    SMouthKey *m_pKeys;             // +0x04

    CPhrase(int keys);
    ~CPhrase();
};

class LipsSyncMng : public sRuntimeInstance
{
public:
    LipsSyncMng();
    virtual ~LipsSyncMng();
    virtual unsigned int GetClassID() { return LIPSSYNCMNG_CLASSID; }
    virtual bool IsKindOf(unsigned int classID) { return classID == LIPSSYNCMNG_CLASSID || sRuntimeInstance::IsKindOf(classID); }
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual int Load(char *data, int size);
    virtual int GetPhrase(char *name, SMouthKey **keys);   // 9
    void Clear();

    std::map<std::string, CPhrase *> m_Phrases; SH3_STL_PAD   // +0x18
};

class LipsSyncMngClass : public sRuntimeClass
{
public:
    LipsSyncMngClass();
    virtual unsigned int GetClassID() { return LIPSSYNCMNG_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int id1);
};

#endif // LIPSSYNC_LIPSSYNCMNG_H
