// Searchlight.h - SH3Sim's searchlight (wpn_Searchlight), moved out of SH3Sim/Searchlight.cpp (cleanup C5)
// for the fight commander (AIFight.cpp).  The file name is ours.
#ifndef SIM_SEARCHLIGHT_H
#define SIM_SEARCHLIGHT_H
#include "Turret.h"

#define SEARCHLIGHT_CLASSID     0x3A90DB65

// vftable 0x10035c30 (29 slots), 0x144 bytes.
class wpn_Searchlight : public obj_Turret
{
public:
    SSimAutoList m_List;                    // +0x11C  (+0x128: the owner)
    int      m_n12C;                        // +0x12C  the owner's controller found by Init (holds the light list at +8)
    char    *m_pBeam;                       // +0x130  "beam"
    int      m_n134;                        // +0x134  (float *) the target position (m) or 0
    float    m_v138[3];                     // +0x138  the sweep: signed amplitude (rad), speed (rad/s), current offset

    __declspec(noinline) wpn_Searchlight(sRuntimeInstance **list, sObject *owner) : obj_Turret(list, owner)   // FITTED noinline (out of line in the original: this in esi)
    {
        m_n12C = 0;
        m_pBeam = 0;
        m_n134 = 0;
        m_v138[0] = m_v138[1] = m_v138[2] = 0;
        m_List.m_nC = (int)this;
    }
    wpn_Searchlight(wpn_Searchlight &other) : obj_Turret(other)
    {
        m_List.m_nC = (int)this;
        m_n12C = 0;
        m_pBeam = other.m_pBeam;
        m_n134 = 0;
        m_v138[0] = other.m_v138[0];
        m_v138[1] = other.m_v138[1];
        m_v138[2] = other.m_v138[2];
    }
    virtual ~wpn_Searchlight()
    {
        DeleteBindings();
        if (m_pRoot == this && m_pBeam)     // (p9b: the original frees the "beam" name of the original instance)
            EngFree(m_pBeam);
    }
    virtual unsigned int GetClassID() { return SEARCHLIGHT_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SEARCHLIGHT_CLASSID || obj_Turret::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new wpn_Searchlight(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x10011060
    virtual int Init();                                                    // 0x100110c0
    virtual void Update(float dt);                                         // 0x10011280
    virtual void CreateNet();                                              // 0x10011070
    virtual void SetOn(bool on);                                           // 28 0x10011230
};

// Point the light at `aim` (0: back to rest) with a sweep of `range` at `speed`.   // our name
void __stdcall SimLightSweep(wpn_Searchlight *l, float *aim, float range, float speed);   // 0x10011160 (Searchlight.cpp)

#endif // SIM_SEARCHLIGHT_H
