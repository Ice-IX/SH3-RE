// SimLabel.cpp - _SimLabel, a user label on an object (our file name; the runtime class name
// "_SimLabel", its description and the property name are attested), and the out-of-line members
// of CSimAttached (SimAttached.h), the base of the weapons and parts.  TU 31 of the map in
// re/archive/docs/sh3sim.md: 0x1002dda0-0x1002e72f.  Member names are ours.
#include "SimAttached.h"

#include "../Sim/SimLabel.h"   // _SimLabel (its own header, cleanup C5)

class _SimLabelClass : public CRuntimeProps
{
public:
    _SimLabelClass()
    {
        ExportClass("_SimLabel", "_SimLabel user data.", (RuntimeCategory)1002,
            new CCopyProp("label", "enum{Crue}", "Label", (void *)offsetof(_SimLabel, m_nLabel), 4, 0));
    }
    virtual unsigned int GetClassID() { return SIMLABEL_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int, unsigned int)
    {
        return new _SimLabel(list);
    }
};
ENG_ASSERT_OFFSET(_SimLabel, m_nLabel, 0x28);

static _SimLabelClass s_SimLabelClass;

// FUNCTION: SH3SIM 0x1002dda0 _SimLabel::GetClassID
// FUNCTION: SH3SIM 0x1002ddb0 _SimLabel::IsKindOf
// FUNCTION: SH3SIM 0x1002dde0 _SimLabel::Clone
// FUNCTION: SH3SIM 0x1002de20 _SimLabelClass::CreateInstance
// (0x1002de60 CSimAttached::GetClassID: not annotated)
// FUNCTION: SH3SIM 0x1002e460 ??0_SimLabelClass@@QAE@XZ
// (0x1002f0e0, CSimAttached's ICF-shared ??_G, is annotated in Extensible.cpp)

// FUNCTION: SH3SIM 0x1002e4d0
sRuntimeClass *_SimLabel::GetRuntimeClass()
{
    return &s_SimLabelClass;
}

// ---------------------------------------------------------------- CSimAttached
// FUNCTION: SH3SIM 0x1002e4e0
CSimAttached::CSimAttached(CSimAttached &other) : CSimLinked(other)
{
    m_ppSelf = 0;
    m_nBound = other.m_nBound;
    m_pBoundDamage = other.m_pBoundDamage;
    m_pCrewFactor = other.m_pCrewFactor;
}

// Attaches a part controller made by a unit at run time (e.g. unit_Ship's rudder and propeller
// parts): on obj (or on the host when obj is 0), linked to the host and registered in *self.
// FUNCTION: SH3SIM 0x1002e570
CSimAttached::CSimAttached(sObject *host, CSimAttached **self, sObject *obj, int bound)
    : CSimLinked(obj ? (sRuntimeInstance **)&obj->controllers : &host->subObjects)
{
    target = obj;
    changedFlag = 0;
    enableFlag = 0;
    running = true;
    SetLink(host);
    m_ppSelf = self;
    if (self)
        *self = this;
    m_pBoundDamage = &g_fSimNullRef;
    m_pCrewFactor = &g_fSim108;
    m_nBound = obj ? bound : 0;
    Bind();
}

#include "../SH3Collisions/SH3ZonesCtrl.h"   // CZonesCtrl, CZoneState, CZone (were the CSimValueSrc / CSimValueObj views)

// FUNCTION: SH3SIM 0x1002e650
void CSimAttached::Bind()
{
    sObject *obj = (sObject *)target;
    if (obj) {
        sRuntimeInstance *c;
        for (c = obj->subObjects; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(ZONES_CLASSID))
                goto found;
        c = SimFindCtl(obj, ZONES_CLASSID, false);
found:
        if (c && ((CZonesCtrl *)c)->GetZoneCount()) {
            m_pBoundDamage = &((CZonesCtrl *)c)->m_pStates->m_fLevel;    // (the first zone's damage level)
            return;
        }
    }
    m_pBoundDamage = &g_fSimNullRef;
}

// FUNCTION: SH3SIM 0x1002e6c0
int CSimAttached::Init()
{
    if (CSimController::Init())
        return 1;
    Bind();
    return 0;
}

// A bound part whose object is deleted while its unit lives on does not go away: it re-links
// itself into the unit link's list, reads the constant 1.0 as its damage (destroyed) and forgets
// its object, so the unit still sees a (dead) part in its slot.
// FUNCTION: SH3SIM 0x1002e6e0
void CSimAttached::DeleteMe()
{
    if (m_nBound && m_Link.m_pTarget) {
        Remove();
        Link((sAutoList **)&m_Link.next);
        m_pBoundDamage = &g_fSim108;
        m_nBound = 0;
        target = 0;
        return;
    }
    CSimController::DeleteMe();
}
