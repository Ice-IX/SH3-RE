// CostalDefense.cpp - unit_CostalDefense, the coastal battery controller (our file name; the
// runtime class name and description are attested: "unit_CostalDefense", "Costal battery
// controller").  TU 3 of the map in re/archive/docs/sh3sim.md: 0x10004420-0x1000474f (the functions at
// 0x10004750- belong to the next object).  The member names are ours.
#include "SimUnit.h"
#include "AICmdr.h"   // SSimArmament
#include "../game/UnitInstance.h"   // CUnitInstance::m_unit

#define COSTALDEFENSE_CLASSID   0x332272B3
#define SIMMSG_IID_TARGET       0x4B911073      // SIMMSG_QUERYKIND: the SSimFound interface
#define SIMMSG_IID_178          0xBEFC9973      // SIMMSG_QUERYKIND: the +0x178 interface

// A coastal battery is a static unit: a CSimUnit (box, light) that never moves (empty Update,
// no network side); presumably the unit its guns (attached weapons find their unit by
// FindController) and its AI commander (cmdr_AICostalDefense) belong to.
// SSimFound links it to the game's record of the object; SSimArmament (AICmdr.h) is the armament
// interface (query id 0xBEFC9973: guns, searchlights, the four sensors), unit_Ship's second base too.
class unit_CostalDefense : public CSimUnit, public SSimFound, public SSimArmament
{
public:
    unit_CostalDefense(sRuntimeInstance **list, sObject *owner) : CSimUnit(list, owner) {}
    unit_CostalDefense(unit_CostalDefense &other) : CSimUnit(other) {}
    virtual ~unit_CostalDefense() {}
    virtual unsigned int GetClassID() { return COSTALDEFENSE_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == COSTALDEFENSE_CLASSID || CSimUnit::IsKindOf(id); }
    virtual intptr_t Message(int msg, uintptr_t p1, uintptr_t p2);
    virtual sRuntimeInstance *Clone() { return new unit_CostalDefense(*this); }
    virtual sRuntimeClass *GetRuntimeClass();
    virtual int Init();
    virtual void Update(float dt) {}
    virtual void CreateNet() {}
};

class unit_CostalDefenseClass : public CRuntimeProps
{
public:
    unit_CostalDefenseClass() { ExportClass("unit_CostalDefense", "Costal battery controller", (RuntimeCategory)1001, 0); }
    virtual unsigned int GetClassID() { return COSTALDEFENSE_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, uintptr_t id0, uintptr_t)
    {
        return new unit_CostalDefense(list, (sObject *)id0);
    }
};

static unit_CostalDefenseClass s_CostalDefenseClass;

// Finds the game's record of obj (the sub-object with ids 0xA667529F/0x7C5C6CFF, its +0x28 the
// record) and links to it, so m_p is cleared when the record goes away.  Shared by every unit.
// FUNCTION: SH3SIM 0x10004420
void SSimFound::Find(sRefTarget *obj)
{
    m_Link.Set(0);
    if (obj) {
        sRuntimeInstance *f = obj->subObjects->FindByID(0xA667529F, 0x7C5C6CFF, 0);
        if (f && (m_p = ((CUnitInstance *)f)->m_unit) != 0)
            m_Link.Set((sRefTarget *)f);
    }
}

// FUNCTION: SH3SIM 0x10004490 unit_CostalDefense::IsKindOf
// FUNCTION: SH3SIM 0x100044e0 unit_CostalDefense::Clone
// FUNCTION: SH3SIM 0x10004510 unit_CostalDefense::GetClassID
// FUNCTION: SH3SIM 0x10004520 unit_CostalDefenseClass::CreateInstance
// FUNCTION: SH3SIM 0x10004550 ??0unit_CostalDefense@@QAE@PAPAUsRuntimeInstance@@PAUsObject@@@Z
// FUNCTION: SH3SIM 0x10004600 ??_Gunit_CostalDefense@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x10004640 ??0unit_CostalDefense@@QAE@AAV0@@Z
// FUNCTION: SH3SIM 0x10004410 ?GetNoise@CSimUnit@@UAEMXZ
// FUNCTION: SH3SIM 0x100046c0
sRuntimeClass *unit_CostalDefense::GetRuntimeClass()
{
    return &s_CostalDefenseClass;
}

// FUNCTION: SH3SIM 0x100046d0
intptr_t unit_CostalDefense::Message(int msg, uintptr_t p1, uintptr_t p2)
{
    if (msg == (int)SIMMSG_QUERYKIND) {
        if (p1 == SIMMSG_IID_TARGET)
            return (intptr_t)(SSimFound *)this;
        if (p1 == SIMMSG_IID_178)
            return (intptr_t)(SSimArmament *)this;
    }
    return CSimUnit::Message(msg, p1, p2);
}

// FUNCTION: SH3SIM 0x10004720
int unit_CostalDefense::Init()
{
    int r = CSimUnit::Init();
    if (r)
        return r;
    Find((sRefTarget *)target);
    m_nLight = 0;
    return 0;
}
