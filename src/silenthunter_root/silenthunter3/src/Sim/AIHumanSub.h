// AIHumanSub.h - cmdr_AIHumanSub, the AI commander of the player's submarine (SH3Sim; defined in
// AIHumanSub.cpp, here for the enemy commanders' Detect (AIFight.cpp), which fill its warning contact).
// Member names are ours.
#ifndef SIM_AIHUMANSUB_H
#define SIM_AIHUMANSUB_H
#include "AICmdr.h"

#define AIHUMANSUB_CLASSID      0x3924FC6B

// vftable 0x10036a48 (40 slots), 0x240 bytes.
class cmdr_AIHumanSub : public cmdr_AIShip
{
public:
    CAIPoint m_Point;                       // +0x198

    cmdr_AIHumanSub(sRuntimeInstance **list, sObject *owner) : cmdr_AIShip(list, owner), m_Point(0) {}
    cmdr_AIHumanSub(cmdr_AIHumanSub &other) : cmdr_AIShip(other), m_Point(0) {}
    virtual ~cmdr_AIHumanSub() {}
    virtual unsigned int GetClassID() { return AIHUMANSUB_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == AIHUMANSUB_CLASSID || cmdr_AIShip::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new cmdr_AIHumanSub(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x10018e90
    virtual int Init();                                                    // 0x10018ea0
    virtual void Update(float dt) { cmdr_AIUnit::Update(dt); }
    // slot 32 is cmdr_AIFight's `return true` (0x10001020) in 1.4b's table, not cmdr_AIShip's
    // submarine-contact orders (ReportContact 0x1001aae0).
    virtual bool ReportContact(intptr_t) { return true; }                                // 32 (0x10001020)
};

#endif // SIM_AIHUMANSUB_H
