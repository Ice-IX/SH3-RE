// Flash.h - the lightning action controller (EnvSim.act; __FILE__
// "e:\ubi_projects\silenthunter_root\silenthunter3\src\envsim\Flash.h").
// EngAlloc lines 28 (Clone) and 53 (CreateInstance) are attested: keep them in place.
#ifndef ENVSIM_FLASH_H
#define ENVSIM_FLASH_H
#include "EnvSim.h"
#include "../Sim/SimScene.h"   // CGameSim: the game root
#line 7

#define FLASH_CLASSID     0x417EC9C2

struct FlashEffectName { char name[0x14]; };
// Every MinTime..MaxTime seconds (or on the debug key) clones one of the EffectNames objects at
// Height, MinDistance..MaxDistance from the main camera in a random direction.
class Flash : public sController
{
public:
    sObject         *m_pRoot;           // +0x40  the owner, if it is the game root
    FlashEffectName *m_pEffectNames;    // +0x44  "EffectNames"
    int              m_nEffectNames;    // +0x48
    float            m_fHeight;         // +0x4C  "Height" (20)
    float            m_fMinDistance;    // +0x50  "MinDistance" (120)
    float            m_fMaxDistance;    // +0x54  "MaxDistance" (180)
    float            m_fMinTime;        // +0x58  "MinTime" (2)
    float            m_fMaxTime;        // +0x5C  "MaxTime" (5)
    bool             m_bDebug;          // +0x60  "Debug" (true)
    bool             m_bActive;         // +0x61  set by the debug key
    float            m_fTimer;          // +0x64
    // GC-12: the copy constructor is out of line (Flash.cpp): with the fixes on it copies the properties and
    // resets the runtime members; the original copies nothing (every member of a Clone was heap garbage)
    Flash(Flash &other);
    virtual sRuntimeInstance *Clone() { return new(__FILE__, __LINE__) Flash(*this); }

    Flash(sRuntimeInstance **list, sObject *owner);
    virtual ~Flash() { if (m_pEffectNames) EngFree(m_pEffectNames); }
    virtual unsigned int GetClassID();
    virtual bool IsKindOf(unsigned int classID);
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
};

class FlashClass : public CRuntimeProps
{
public:
    FlashClass();
    virtual unsigned int GetClassID() { return FLASH_CLASSID; }
    //
    //
    //
    //
    //
    //
    //
    //
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new(__FILE__, __LINE__) Flash(list, (sObject *)id0);
    }
};

#endif
