// DamageEffects.h - the "DamageEffects" controller (DamageEffects.cpp): the damage of an object's zones,
// its sinking and the network replication of the damage.  ColisionableObject.cpp starts it (CreateDamage,
// m_vDir), Debris.cpp creates it for a sinking piece of wreckage.  Our member names.
#ifndef SH3COL_DAMAGEEFFECTS_H
#define SH3COL_DAMAGEEFFECTS_H
#include "../Kernel/Kernel.h"
#include "SH3ColMessages.h"         // CDamageMessage, ISaveLoad

#define DAMAGEEFFECTS_CLASSID   0x3697E86F

class CZone;                        // SH3ZonesCtrl.h
struct CZoneState;
class CZonesCtrl;
class CObjectRemains;               // ObjectRemains.cpp

class DamageEffects : public sController, public CDamageMessage, public ISaveLoad
{
public:
    bool          m_bStarted;       // +0x78
    float         m_fSinkDepth;     // +0x7C
    float         m_fSinkSpeed;     // +0x80
    float         m_fFadeTime;      // +0x84
    float         m_fLastDepth;     // +0x88
    bool          m_bMaster;        // +0x8C
    sObject      *m_pRoot;          // +0x90
    CZonesCtrl  *m_pZones;         // +0x94
    CObjectRemains *m_pRemains;     // +0x98
    float         m_vDir[3];        // +0x9C
    float        *m_pLevels;        // +0xA8
    int           m_nState;         // +0xAC
    int           m_nSeed;          // +0xB0  the received sinking seed (CDamageObjMessage)
    float         m_fSendTimer;     // +0xB4

    DamageEffects(sRuntimeInstance **list, unsigned int owner, int);
    DamageEffects(DamageEffects &other);
    virtual ~DamageEffects();
    virtual unsigned int GetClassID() { return DAMAGEEFFECTS_CLASSID; }
    virtual bool IsKindOf(unsigned int id);
    virtual int Message(int msg, unsigned int p1, unsigned int p2);
    virtual sRuntimeInstance *Clone() { return new DamageEffects(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual void Action(float dt);
    virtual void *GetInterface(unsigned int iid, unsigned short role);
    virtual bool HandleMessage(IBaseObject *sender);
    virtual void ConfigObject(unsigned int cfg);
    virtual int InstantSave(IMessenger *messenger, char const *const file, char const *const name);

    void Explode(CZone *zone);
    bool Sink(float *dir, CZonesCtrl *zones);
    void StartEffect(CZoneState *zone, float *pos);
    int Flood(float dt);
};

#endif // SH3COL_DAMAGEEFFECTS_H
