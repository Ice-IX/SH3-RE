// SimLabel.h - _SimLabel, a user label on an object (SH3Sim; defined in SimLabel.cpp, here for
// SimSetVisibleIf (Sim.cpp), which looks for a label value).  Member names are ours.
#ifndef SIM_SIMLABEL_H
#define SIM_SIMLABEL_H
#include "../Kernel/Kernel.h"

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

#endif // SIM_SIMLABEL_H
