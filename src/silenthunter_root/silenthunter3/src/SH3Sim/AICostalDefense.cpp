// AICostalDefense.cpp - cmdr_AICostalDefense, the AI commander of the coastal batteries (FITTED
// file name; the runtime class name "cmdr_AICostalDefense" and its description are attested).
// TU 16 of the map in re/docs/sh3sim.md: 0x10016320-0x100165ff.  It opens with cmdr_AIFight's
// NewPoint and holds cmdr_AIFight's ??_G and Update, which this object references first.
//
// Image: SH3Sim.act.  In game terms: the AI of a coastal battery or shore installation.  It adds
// nothing to cmdr_AIFight: the battery detects with its sensors and engages with its guns and
// searchlights exactly as the fight commander does (AIFight.cpp), and never moves.
#include "AICmdr.h"

#define AICOSTALDEFENSE_CLASSID 0x9DCC6793

// vftable 0x10036698 (35 slots), 0xf8 bytes.
class cmdr_AICostalDefense : public cmdr_AIFight
{
public:
    cmdr_AICostalDefense(sRuntimeInstance **list, sObject *owner) : cmdr_AIFight(list, owner) {}
    cmdr_AICostalDefense(cmdr_AICostalDefense &other) : cmdr_AIFight(other) {}
    virtual unsigned int GetClassID() { return AICOSTALDEFENSE_CLASSID; }
    virtual bool IsKindOf(unsigned int id) { return id == AICOSTALDEFENSE_CLASSID || cmdr_AIFight::IsKindOf(id); }
    virtual sRuntimeInstance *Clone() { return new cmdr_AICostalDefense(*this); }
    virtual sRuntimeClass *GetRuntimeClass();                              // 0x10016590
    virtual int Init();                                                    // 0x100165a0
};

class cmdr_AICostalDefenseClass : public cmdr_AIFightClass
{
public:
    cmdr_AICostalDefenseClass()
    {
        ExportClass("cmdr_AICostalDefense", "Costal defense unit AI commander.", (RuntimeCategory)1001, 0);
    }
    virtual unsigned int GetClassID() { return AICOSTALDEFENSE_CLASSID; }
    virtual sRuntimeInstance *CreateInstance(sRuntimeInstance **list, unsigned int id0, unsigned int)
    {
        return new cmdr_AICostalDefense(list, (sObject *)id0);
    }
};

static cmdr_AICostalDefenseClass s_AICostalDefenseClass;

// FUNCTION: SH3SIM 0x10016320 cmdr_AIFight::NewPoint
// FUNCTION: SH3SIM 0x10016360 cmdr_AICostalDefense::IsKindOf
// FUNCTION: SH3SIM 0x100163b0 cmdr_AICostalDefense::Clone
// FUNCTION: SH3SIM 0x10016420 cmdr_AICostalDefense::GetClassID
// FUNCTION: SH3SIM 0x10016430 cmdr_AICostalDefenseClass::CreateInstance
// FUNCTION: SH3SIM 0x100164b0 ??0cmdr_AICostalDefenseClass@@QAE@XZ
// FUNCTION: SH3SIM 0x10016520 ??_Gcmdr_AIFight@@UAEPAXI@Z
// FUNCTION: SH3SIM 0x100165b0 cmdr_AIFight::Update

// FUNCTION: SH3SIM 0x10016590
sRuntimeClass *cmdr_AICostalDefense::GetRuntimeClass()
{
    return &s_AICostalDefenseClass;
}

// FUNCTION: SH3SIM 0x100165a0
int cmdr_AICostalDefense::Init()
{
    return cmdr_AIFight::Init();
}
