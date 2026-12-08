// SimLabel.cpp - _SimLabel, a user label on an object (our file name; the runtime class name
// "_SimLabel", its description and the property name are attested), and the out-of-line members
// of CSimAttached (SimAttached.h), the base of the weapons and parts.  TU 31 of the map in
// re/docs/sh3sim.md: 0x1002dda0-0x1002e72f.  Member names are ours.
#include "SimAttached.h"

#define SIMLABEL_CLASSID        0x35D41AB3

// The label object (0x2c bytes, vftable 0x10038c7c).  Editor user data put on a sub-object: its
// only value is "Crue" (0; presumably crew).  SimSetVisibleIf (Sim.cpp) hides or shows the
// sub-tree that carries a label with a given value.
class _SimLabel : public sRefTarget
{
public:
    int m_nLabel;                           // +0x28  "label"

    _SimLabel(sRuntimeInstance **list) : sRefTarget(list) { m_nLabel = 0; }
    _SimLabel(_SimLabel &other) : sRefTarget(0) { m_nLabel = other.m_nLabel; }
    virtual unsigned int GetClassID() { return SIMLABEL_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == SIMLABEL_CLASSID || sRefTarget::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new _SimLabel(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x1002e4d0
};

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
// (0x1002de60 CSimAttached::GetClassID: our link emits it in an earlier object; not annotated)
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
    m_nA0 = other.m_nA0;
    m_pA4 = other.m_pA4;
    m_pA8 = other.m_pA8;
}

// Attaches a part controller made by a unit at run time (e.g. unit_Ship's rudder and propeller
// parts): on obj (or on the host when obj is 0), linked to the host and registered in *self.
// FUNCTION: SH3SIM 0x1002e570
CSimAttached::CSimAttached(sObject *host, CSimAttached **self, sObject *obj, int bound)
    : CSimLinked(obj ? (sRuntimeInstance **)&obj->controllers : &host->subObjects)
{
    target = obj;
    _unk_0x34 = 0;
    _unk_0x38 = 0;
    running = true;
    SetLink(host);
    m_ppSelf = self;
    if (self)
        *self = this;
    m_pA4 = &g_fSimNullRef;
    m_pA8 = &g_fSim108;
    m_nA0 = obj ? bound : 0;
    Bind();
}

// The provider of the bound value (class id 0x1d477b17): a sub-object or controller of the
// target whose slot 11 says whether it is valid and whose +0x38 record holds the value at +0x14.   // FITTED
class CSimValueSrc : public sRefTarget
{
public:
    int   m_n28, m_n2C, m_n30, m_n34;
    char *m_p38;
    virtual int IsValid();                                                 // 11
};

// FUNCTION: SH3SIM 0x1002e650
void CSimAttached::Bind()
{
    sObject *obj = (sObject *)target;
    if (obj) {
        sRuntimeInstance *c;
        for (c = obj->subObjects; c; c = (sRuntimeInstance *)c->next)
            if (c->IsKindOf(0x1D477B17))
                goto found;
        c = SimFindCtl(obj, 0x1D477B17, false);
found:
        if (c && ((CSimValueSrc *)c)->IsValid()) {
            m_pA4 = (float *)(((CSimValueSrc *)c)->m_p38 + 0x14);
            return;
        }
    }
    m_pA4 = &g_fSimNullRef;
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
    if (m_nA0 && m_Link.m_pTarget) {
        Remove();
        Link((sAutoList **)&m_Link.next);
        m_pA4 = &g_fSim108;
        m_nA0 = 0;
        target = 0;
        return;
    }
    CSimController::DeleteMe();
}
