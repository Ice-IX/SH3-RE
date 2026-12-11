// Bold.cpp - amun_Bold, the submarine's decoy (our file name; the runtime class name
// "amun_Bold", its description and the property names are attested).  TU 21 of the map in
// re/docs/sh3sim.md: 0x1001e700-0x1001ee1f.  It opens with the ammunition base's out-of-line
// members (Amun.h).  Member names are ours.
//
// Image: SH3Sim.act.  In game terms: the "Bold" (Pillenwerfer) sonar decoy ejected by a U-boat.
// It is a small floating hydrodynamic object (obj_Hydro) that, while its life time runs, shows
// enemy active sonar a large apparent reflecting surface ("surface", m2) and makes "noise" for
// hydrophones; it registers as a sonar contact (a CUnit of type 200) and gets a minimal AI
// commander so the sensors see it as a unit.  When the life time is over it is detached from its
// parent and stops reporting the apparent surface.
//
// The file also holds CSimAmmo's members, the common base of all ammunition: every live round
// takes one of 1024 global slots (s_ap44988) so the game can enumerate projectiles.
#include "Amun.h"
#include "Hydro.h"
#include "AICmdr.h"
#include "../property/property.h"

#define BOLD_CLASSID            0x4F976C43
#define SIMMSG_AMMOHIT          0x2DD7AA03      // to the hit unit's target interface   // our name

// FUNCTION: SH3SIM 0x1001e700
int CSimAmmo::GetSlot()
{
    return m_nSlot;
}

// FUNCTION: SH3SIM 0x1001e710
unsigned int CSimAmmo::GetClassID()
{
    return SIMAMMO_CLASSID;
}

// FUNCTION: SH3SIM 0x1001e720
bool CSimAmmo::IsKindOf(unsigned int id)
{
    return id == SIMAMMO_CLASSID || CSimController::IsKindOf(id);
}

// FUNCTION: SH3SIM 0x1001e760 ??0CSimAmmo@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z
CSimAmmo::CSimAmmo(sRuntimeInstance **list, sObject *owner) : CSimController(list, owner)
{
    for (m_nSlot = 0; m_nSlot < 1024; m_nSlot++) {
        if (s_ap44988[m_nSlot] == 0) {
            s_ap44988[m_nSlot] = this;
            break;
        }
    }
    m_b9C = false;
    m_pA0 = 0;
}

// FUNCTION: SH3SIM 0x1001e830 ??0CSimAmmo@@QAE@AAV0@@Z
CSimAmmo::CSimAmmo(CSimAmmo &other) : CSimController(other)
{
    m_nSlot = other.m_nSlot;
    m_b9C = other.m_b9C;
    m_pA0 = 0;
}

// The common hit reaction: tells the hit unit's (master copy's) target interface that this round
// hit it (SIMMSG_AMMOHIT, p1 = the round); damage itself is computed elsewhere.
// FUNCTION: SH3SIM 0x1001e8a0
void CSimAmmo::Hit(CSimController *by)
{
    CSimController *unit = *(CSimController **)((char *)by + 0x58);
    if (unit && unit->m_bMaster) {
        sRuntimeInstance *f = *(sRuntimeInstance **)((char *)unit + 0x130);
        if (f && f->next)
            ((sVirtual *)f->next)->Message(SIMMSG_AMMOHIT, (unsigned int)this, 0);
    }
}

// vftable 0x10036ef8 (41 slots), 0x2c8 bytes.  The SSimFound pointer (+0x130) holds the
// bold's CUnit (the sonar contact record).
class amun_Bold : public obj_Hydro
{
public:
    sObject *m_pBubbles;                    // +0x2B8  "bubbles"
    float    m_fLife;                       // +0x2BC  "life_time" (minutes; seconds after Init)
    float    m_fSurface;                    // +0x2C0  "surface"
    float    m_fNoise;                      // +0x2C4  "noise"

    __declspec(noinline) amun_Bold(sRuntimeInstance **list, sObject *owner);   // 0x1001eb20 (this esi)   // FITTED noinline
    amun_Bold(amun_Bold &other) : obj_Hydro(other)
    {
        m_pBubbles = other.m_pBubbles;
        m_fLife = other.m_fLife;
        m_fSurface = other.m_fSurface;
        m_fNoise = other.m_fNoise;
    }
    __forceinline virtual ~amun_Bold()   // FITTED forceinline (inlined in its ??_G in the original)
    {
        if (m_p)
            delete (CUnit *)m_p;
    }
    virtual unsigned int GetClassID() { return BOLD_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == BOLD_CLASSID || obj_Hydro::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new amun_Bold(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x1001ec30
    virtual void Destroy(bool detach);                                     // 21 0x1001ec40
    virtual int Init();                                                    // 0x1001ecc0
    virtual void Update(float dt);                                         // 0x1001edb0
    virtual float GetWetArea(float *dir, float lo, float hi);              // 37 0x1001ec50
    virtual float vf39();                                                  // 0x1001eca0
};

class amun_BoldClass : public CRuntimeProps
{
public:
    amun_BoldClass()
    {
        ExportClass("amun_Bold", "Bold Controller.", (RuntimeCategory)1001,
            new CInstanceProp("bubbles", "object", "Bold's bubbles effect.", (void *)offsetof(amun_Bold, m_pBubbles),
                (sRuntimeInstance **)&sObject::globallist, 0, 0,
            new CCopyProp("life_time", "float", "The bold's life time [min].", (void *)offsetof(amun_Bold, m_fLife), 4,
            new CCopyProp("surface", "float", "The apparent bold's surface [m2].", (void *)offsetof(amun_Bold, m_fSurface), 4,
            new CCopyProp("noise", "float", "The bold's noise [>=0].", (void *)offsetof(amun_Bold, m_fNoise), 4, 0)))));
    }
    virtual unsigned int GetClassID() { return BOLD_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new amun_Bold(list, (sObject *)id0);
    }
};
ENG_ASSERT_OFFSET(amun_Bold, m_pBubbles, 0x2b8);
ENG_ASSERT_OFFSET(amun_Bold, m_fLife, 0x2bc);
ENG_ASSERT_OFFSET(amun_Bold, m_fSurface, 0x2c0);
ENG_ASSERT_OFFSET(amun_Bold, m_fNoise, 0x2c4);

static amun_BoldClass s_BoldClass;

// FUNCTION: SH3SIM 0x1001e8e0 amun_Bold::GetClassID
// FUNCTION: SH3SIM 0x1001e8f0 amun_Bold::IsKindOf
// FUNCTION: SH3SIM 0x1001e940 amun_Bold::Clone
// FUNCTION: SH3SIM 0x1001e9b0 amun_BoldClass::CreateInstance
// FUNCTION: SH3SIM 0x1001e9e0 ??0amun_BoldClass@@QAE@XZ
// FUNCTION: SH3SIM 0x1001ebc0 ??_Gamun_Bold@@UAEPAXI@Z

// FUNCTION: SH3SIM 0x1001eb20 ??0amun_Bold@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z
amun_Bold::amun_Bold(sRuntimeInstance **list, sObject *owner) : obj_Hydro(list, owner)
{
    m_pBubbles = 0;
    m_fNoise = 0;
    m_f17C = 0.05f;
    m_Coef[0].m_f4 = 0;
    m_fLife = 15.0f;
    m_fSurface = 300.0f;
    m_n294 = 4;
    m_Coef[0].m_f0 = 0.025f;
    m_Coef[0].m_f8 = 0.3f;
    m_Coef[0].m_fC = 0.3f;
    m_Coef[0].m_f10 = 0.3f;
    m_Coef[1].m_f4 = 0;
    m_Coef[1].m_f0 = m_f17C;
    m_Coef[1].m_f8 = 0.3f;
    m_Coef[1].m_fC = 0.3f;
    m_Coef[1].m_f10 = 0.3f;
}

// FUNCTION: SH3SIM 0x1001ec30
sRuntimeClass *amun_Bold::GetRuntimeClass()
{
    return &s_BoldClass;
}

// FUNCTION: SH3SIM 0x1001ec40
void amun_Bold::Destroy(bool detach)
{
    CSimController::Destroy(detach);
}

// The area active sonar sees (as for any unit, the submerged area in the direction `dir` between
// depths lo..hi): while the decoy is alive and in the band it reports its apparent "surface"
// instead of its tiny real one.
// FUNCTION: SH3SIM 0x1001ec50
float amun_Bold::GetWetArea(float *dir, float lo, float hi)
{
    float r = CSimUnit::GetWetArea(dir, lo, hi);
    if (r != 0 && m_fLife > 0)
        return m_fSurface;
    return r;
}

// The unit's radiated noise as hydrophones hear it (slot 39; never exactly 0).
// FUNCTION: SH3SIM 0x1001eca0
float amun_Bold::vf39()
{
    return SimMax(m_fNoise, 1e-6f);
}

// Life time minutes -> seconds; creates the sonar contact record (CUnit type 200), the bubbles
// effect under the decoy and a plain cmdr_AIUnit so the decoy takes part in the sensor logic.
// FUNCTION: SH3SIM 0x1001ecc0
int amun_Bold::Init()
{
    int r = obj_Hydro::Init();
    if (r)
        return r;
    m_fLife *= 60.0f;
    CUnit *u = new CUnit;
    m_p = u;
    u->m_eType = 200;
    sObject *src = m_pBubbles;
    sObject *obj = (sObject *)target;
    if (src) {
        sObject *b = (sObject *)src->Clone();
        b->RecCloneSubHierarchy(src);
        b->ChangeParent(obj, false);
        b->local.t[0] = 0;
        b->local.t[1] = 0;
        b->local.t[2] = 0;
        b->local.flag = true;
        b->UpdateMatrix(1);
    }
    m_bStarted = true;
    cmdr_AIUnit *ai = new cmdr_AIUnit((sRuntimeInstance **)&((sObject *)target)->_unk_0xa0, (sObject *)m_pGame);   // the scene (CGameSim, an sObject)
    ai->Assign(target, 0, 0);
    ai->Reset();
    ai->Action(0);
    return 0;
}

// Floats as a hydro object; when the life time expires the decoy is detached from its parent and
// m_f17C (obj_Hydro's mass, as BoldsLauncher.cpp reads it) is raised by 10%, presumably so that the
// spent decoy sinks.
// FUNCTION: SH3SIM 0x1001edb0
void amun_Bold::Update(float dt)
{
    obj_Hydro::Update(dt);
    if (m_fLife >= 0) {
        m_fLife -= dt;
        if (m_fLife < 0) {
            m_f17C *= 1.1f;
            sObject *obj = (sObject *)target;
            SimDetach(obj, obj->parent);
        }
    }
}
