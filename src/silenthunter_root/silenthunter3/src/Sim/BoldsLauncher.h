// BoldsLauncher.h - SH3Sim's decoy (Bold) launcher of the submarine, moved out of SH3Sim/BoldsLauncher.cpp
// (cleanup C5) for sh3.exe's decoy order.  The file name is ours.
#ifndef SIM_BOLDSLAUNCHER_H
#define SIM_BOLDSLAUNCHER_H
#include "SimAttached.h"

#define BOLDSLAUNCHER_CLASSID   0x779778B3

// vftable 0x10034f40 (27 slots), 0xbc bytes.
class wpn_BoldsLauncher : public CSimAttached
{
public:
    sObject *m_pSub;                        // +0xAC  the submarine's object
    int      m_nBolds;                      // +0xB0  "bolds_count"
    float    m_fSpeed;                      // +0xB4  "eject_speed"
    sObject *m_pEffect;                     // +0xB8  "eject_effect"

    __declspec(noinline) wpn_BoldsLauncher(sRuntimeInstance **list, sObject *owner) : CSimAttached(list, owner)   // FITTED noinline (out of line in the original: this in edx)
    {
        m_pSub = 0;
        m_pEffect = 0;
        m_nBolds = 10;
        m_fSpeed = 5.0f;
    }
    wpn_BoldsLauncher(wpn_BoldsLauncher &other) : CSimAttached(other)
    {
        m_pSub = other.m_pSub;
        m_nBolds = other.m_nBolds;
        m_fSpeed = other.m_fSpeed;
        m_pEffect = other.m_pEffect;
    }
    virtual unsigned int GetClassID() { return BOLDSLAUNCHER_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == BOLDSLAUNCHER_CLASSID || CSimAttached::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new wpn_BoldsLauncher(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x1000bd70
    virtual int Init();                                                    // 0x1000c010
    virtual void CreateNet();                                              // 0x1000bd80
    virtual int Fire();                                                  // 26 0x1000bdc0
};

#endif // SIM_BOLDSLAUNCHER_H
