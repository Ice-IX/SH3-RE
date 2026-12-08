// Funnel.cpp - obj_Funnel, a ship's funnel with its smoke effect (our file name; the runtime
// class name "obj_Funnel", its description and the property names are attested).  TU 36 of the
// map in re/docs/sh3sim.md: 0x1002f670-0x1002faaf.  Its inline members (GetClassID, IsKindOf,
// Clone, CreateInstance) lie in TU 31's class-definition block in the original
// (0x1002e240-0x1002e2ef); our link emits them here.  Member names are ours.
#include "SimAttached.h"
#include "../property/property.h"
#include "../Stability/Stability.h"
#define FUNNEL_CLASSID          0x3F169C61

// The smoke effect's controller as the funnel sees it.   // FITTED stand-in
struct SSimSmoke
{
    char  _0[0x60];
    float m_f60;                            // +0x60  the emitter's height
    int   m_n64;
    bool  m_b68;                            // +0x68  changed
};

// The target geometry's bounding box (as SimUnit.cpp's).   // FITTED stand-in
struct SSimGeomBox
{
    char  _0[0x70];
    float vMin[3];                          // +0x70
    float vMax[3];                          // +0x7C
};

// Clear a link: detach from the target and notify the owner (CSimLink's inline pattern; the same
// helper as AICmdr.h's).   // FITTED
__forceinline void SimUnlink(CSimLink *l)   // FITTED forceinline (LTCG keeps it out of line otherwise)
{
    if (l->m_pTarget) {
        l->Remove();
        l->m_pTarget = 0;
        l->Notify();
    }
}

// vftable 0x10038b60 (26 slots), 0xf8 bytes.
class obj_Funnel : public CSimAttached
{
public:
    sObject *m_pSmoke;                      // +0xAC  "smoke"
    int      m_nShaft;                      // +0xB0  "shaft"
    CSimLink m_Smoke;                       // +0xB4  the smoke effect's instance

    __declspec(noinline) obj_Funnel(sRuntimeInstance **list, sObject *owner) : CSimAttached(list, owner)   // FITTED noinline (out of line in the original: this in edx)
    {
        m_pSmoke = 0;
        m_nShaft = 0;
    }
    __declspec(noinline) obj_Funnel(obj_Funnel &other) : CSimAttached(other)   // FITTED noinline (this edi)
    {
        m_pSmoke = other.m_pSmoke;
        m_nShaft = other.m_nShaft;
    }
    virtual unsigned int GetClassID() { return FUNNEL_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == FUNNEL_CLASSID || CSimAttached::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new obj_Funnel(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x1002f860
    virtual void DeleteMe();                                               // 0x1002f870
    virtual int Init();                                                    // 0x1002f980
    virtual bool OnLinkDeleted();                                          // 25 0x1002f930
};

class obj_FunnelClass : public CRuntimeProps
{
public:
    __declspec(noinline) obj_FunnelClass();    // 0x1002f670 (this in ebx)
    virtual unsigned int GetClassID() { return FUNNEL_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new obj_Funnel(list, (sObject *)id0);
    }
};

static obj_FunnelClass s_FunnelClass;

// FUNCTION: SH3SIM 0x1002e240 obj_Funnel::GetClassID
// FUNCTION: SH3SIM 0x1002e250 obj_Funnel::IsKindOf
// FUNCTION: SH3SIM 0x1002e290 obj_Funnel::Clone
// FUNCTION: SH3SIM 0x1002e2c0 obj_FunnelClass::CreateInstance
// FUNCTION: SH3SIM 0x1002f730 ??0obj_Funnel@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z
// FUNCTION: SH3SIM 0x1002f7a0 ??_Gobj_Funnel@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x1002f7f0 ??0obj_Funnel@@QAE@AAV0@@Z

// FUNCTION: SH3SIM 0x1002f670
obj_FunnelClass::obj_FunnelClass()
{
    ExportClass("obj_Funnel", "obj_Funnel Controller.", (RuntimeCategory)1000,
        new CInstanceProp("smoke", "object->ScalableParticleEffect", "The funnel's smoke effect.", (void *)offsetof(obj_Funnel, m_pSmoke),
            (sRuntimeInstance **)sObject::globallist, 0, 0,
        new CCopyProp("shaft", "int", "Index of the attached shaft.", (void *)offsetof(obj_Funnel, m_nShaft), 4, 0)));
}
ENG_ASSERT_OFFSET(obj_Funnel, m_pSmoke, 0xac);
ENG_ASSERT_OFFSET(obj_Funnel, m_nShaft, 0xb0);

// FUNCTION: SH3SIM 0x1002f860
sRuntimeClass *obj_Funnel::GetRuntimeClass()
{
    return &s_FunnelClass;
}

// When the funnel goes, the smoke emitter is lowered by the funnel's height and released.
// FUNCTION: SH3SIM 0x1002f870
void obj_Funnel::DeleteMe()
{
    if (target && m_Smoke.m_pTarget) {
        SSimGeomBox *box = (SSimGeomBox *)((sObject *)target)->geometry;
        SSimSmoke *s = (SSimSmoke *)m_Smoke.m_pTarget;
        s->m_f60 -= box->vMax[1] - box->vMin[1];
        s->m_b68 = true;
        SimUnlink(&m_Smoke);
    }
    CSimAttached::DeleteMe();
}

// FUNCTION: SH3SIM 0x1002f930
bool obj_Funnel::OnLinkDeleted()
{
    SimUnlink(&m_Smoke);
    return true;
}

// The smoke effect's controller (class 0x36BAFC7F, another module's).   // our view
struct CSimSmokeCtl
{
    virtual void v0(); virtual void v1(); virtual void v2(); virtual void v3(); virtual void v4();
    virtual void v5(); virtual void v6(); virtual void v7(); virtual void v8(); virtual void v9();
    virtual void v10(); virtual void v11(); virtual void v12(); virtual void v13();
    virtual void Attach(void *ship, void *emitter, int, int, float, int);   // 14
};

// A clone of src (with its hierarchy) under parent at (x, y, z); none without src.   // FITTED
__forceinline sObject *SimCloneAt(sObject *src, sObject *parent, float x, float y, float z)
{
    if (!src)
        return 0;
    sObject *s = (sObject *)src->Clone();
    s->RecCloneSubHierarchy(src);
    s->ChangeParent(parent, false);
    s->local.t[1] = y;
    s->local.t[0] = x;
    s->local.t[2] = z;
    s->local.flag = true;
    s->UpdateMatrix(1);
    return s;
}

// Clone the smoke at the funnel's top (beside the funnel, under its parent), link it, and attach
// it to the ship's emitter of the shaft (unit_Ship +0x308/+0x324, clamped).
// (+0x308 is the engine's per-propeller rpm ratio array, SShip300::m_p8: the smoke follows how
// hard the shaft's engine works.)
// FUNCTION: SH3SIM 0x1002f980
int obj_Funnel::Init()
{
    if (CSimAttached::Init())
        return 1;
    if (!FindController(0, 0x2DD99997, 0))
        return 1;
    sObject *obj = (sObject *)target;
    float x = obj->local.t[0];
    float y = ((SSimGeomBox *)obj->geometry)->vMax[1] + obj->local.t[1];
    sObject *parent = obj->parent;
    sObject *src = m_pSmoke;
    float z = obj->local.t[2];
    m_Smoke.Set(SimCloneAt(src, parent, x, y, z));
    if (m_Smoke.m_pTarget) {
        char *ship = (char *)m_Link.m_pTarget;
        CSimSmokeCtl *c = (CSimSmokeCtl *)SimFindCtl((sObject *)m_Smoke.m_pTarget, 0x36BAFC7F, false);
        if (c) {
            int i = m_nShaft;
            int n = *(int *)(ship + 0x324) - 1;
            if (i < 0)
                i = 0;
            else if (i > n)
                i = n;
            STAB_RETV(i < 0 || (i > 0 && !*(char **)(ship + 0x308)), 1) c->Attach(ship, *(char **)(ship + 0x308) + i * 4, 0, 1, 1.0f, 0);   // SIM-12: no propellers: m_p8[-1] or a wild pointer (a NULL source, i == 0, is tolerated: SH3Collisions 0x1000971a)
            running = false;
            return 0;
        }
    }
    return 1;
}
