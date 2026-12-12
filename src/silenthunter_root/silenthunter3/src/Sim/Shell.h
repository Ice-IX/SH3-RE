// Shell.h - amun_Shell, a gun's shell (SH3Sim's Shell.cpp; our file name): wpn_Cannon fires it (m_vC0, m_fBC,
// m_fRange), SimNet sends it.
#ifndef SIM_SHELL_H
#define SIM_SHELL_H
#include "Amun.h"

#define SHELL_CLASSID           0x2F9CF7DC

// vftable 0x10037458 (27 slots), 0xcc bytes.
class amun_Shell : public CSimAmmo
{
public:
    sObject *m_pTrace;                      // +0xA8  "trace"
    sObject *m_pSplash;                     // +0xAC  "splash"
    sObject *m_pExplosion;                  // +0xB0  "explosion"
    sObject *m_pEffect;                     // +0xB4  "Detonation/effect"
    float    m_fRange;                      // +0xB8  "Detonation/range" (m; scene units after Init)
    float    m_fBC;                         // +0xBC  air drag coefficient (1/s, linear in the velocity)
    float    m_vC0[3];                      // +0xC0  velocity (scene units/s)

    __declspec(noinline) amun_Shell(sRuntimeInstance **list, sObject *owner);   // 0x10020530 (this edx)   // FITTED noinline
    __declspec(noinline) amun_Shell(amun_Shell &other);                   // 0x100205e0 (this esi, other edi)   // FITTED noinline
    virtual unsigned int GetClassID() { return SHELL_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SHELL_CLASSID || CSimAmmo::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new amun_Shell(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x10020660
    virtual int Init();                                                    // 0x10020670
    virtual void Update(float dt);                                         // 0x100206f0
};

#endif // SIM_SHELL_H
